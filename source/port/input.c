#define _GNU_SOURCE
// GPL-3.0-or-later. Linux input adapter for JF PC Native Controls.
#include "pengvin_mod.h"
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
extern int steer(bool active, int dx, float speed);
static pengvin_host_api_t api;
static atomic_bool phone, steering, menu;
static atomic_int mx, my, click, level = 5, step = 70;
static atomic_uint previous;
static int held, turn, mapHeld;
static atomic_int pendingPin;
static double pinTime;
static double left, gap;
static atomic_bool touchEnabled = true, phoneContext;
static atomic_uint phoneHeld[256];
#include "hooks.h"
#include "map.h"
#include <ctype.h>
#include <math.h>
#include <pthread.h>
#include <unistd.h>
#include "lift.h"
static atomic_bool hot;
#include "ring_prompt.h"
static atomic_uint ringMask;
static char cue[4][24];
#include "panel.h"
#include "canvas.h"
#include "controls.h"
#include "context.h"
#include "horn.h"
static atomic_bool mapBlocked[256];
static bool mapMouseMode(void) {
  unsigned ctx = mapContext;
  return cursorMode && !menu && !phone &&
         (onMap() || hostMap ||
          ((ctx & (1u << MAPMOVE)) && (ctx & (1u << MAPOK))));
}
static bool blockMapMovement(unsigned k, bool down) {
  // Match releases even if F2 or the map closes before key-up.
  if (!down)
    return atomic_exchange(&mapBlocked[k], false);
  if (mapBlocked[k])
    return true;
  if (!mapMouseMode() || !(k == 'W' || k == 'A' || k == 'S' || k == 'D'))
    return false;
  mapBlocked[k] = true;
  return true;
}
// Send navigation directly to the paired pad, bypassing shared gameplay
// bindings.
static bool phoneKey(unsigned k, bool down) {
  unsigned button = phoneHeld[k];
  if (button) {
    if (!down) {
      button = atomic_exchange(&phoneHeld[k], 0);
      if (button > 1)
        pairedEvent(button, 11, 0.f);
    }
    return true;
  }
  if (!down || menu || !(phoneContext || phone))
    return false;
  if (binds[PHONEBACK][k]) {
    if (phone && touchEnabled) {
      click = 27;
      phoneHeld[k] = 1;
      return true;
    }
    button = 0x3005;
  } else switch (k) {
  case 38:
    button = 0x3000;
    break;
  case 39:
    button = 0x3001;
    break;
  case 40:
    button = 0x3002;
    break;
  case 37:
    button = 0x3003;
    break;
  case 13:
    button = 0x3006;
    break;
  case 27:
    phoneHeld[k] = 1;
    return true;
  case 8:
    button = 0x3005;
    break;
  default:
    return false;
  }
  if (touchEnabled && touch && button != 0x3005)
    phoneHeld[k] = 1;
  else if (pairedEvent(button, 7, 1.f))
    phoneHeld[k] = button;
  else
    return false;
  return true;
}
// Own both edges even if a menu opens between press and release.
static atomic_bool shortcutHeld[256];
static atomic_bool digitPending;
static bool keypadContext(unsigned ctx) {
  return !(ctx & ((1u << PLAY) | (1u << VEHACCEL) | (1u << MAPMOVE) |
                  (1u << MAPOK) | (1u << HOTX) | (1u << WEAPON_TAB))) &&
         (ctx & (1u << CONTEXT_ACTION)) &&
         (ctx & ((1u << MINI_ACTION) | (1u << MINI_QUIT)));
}
static bool gameplayKey(unsigned k, bool down, unsigned repeat) {
  if (!down)
    return atomic_exchange(&shortcutHeld[k], false);
  if (shortcutHeld[k])
    return true;
  if (repeat || menu || phone || phoneContext || hostMap || onMap() ||
      gymActive || hot || radioActive(milliseconds()))
    return false;
  unsigned ctx = mapContext;
  bool driving = ctx & (1u << VEHACCEL);
  bool foot = !driving && mapGameplay(ctx) && (ctx & (1u << PHONE_AVAILABLE));
  if (binds[DIGITKEY][k] || binds[INTERACTKEY][k]) {
    if (!driving && !foot)
      fprintf(stderr, "JF digit candidate ctx=%x keypad=%d\n", ctx, keypadContext(ctx));
    if (keypadContext(ctx)) {
      if (binds[DIGITKEY][k])
        digitPending = true;
      shortcutHeld[k] = true;
      return true;
    }
  }
  // PengVIn translates held arrows into D-pad state independently of F2.
  if ((foot && (k == 'Z' || k == 38 || k == 39 || k == 40)) ||
      (driving && (k == 37 || k == 38 || k == 40))) {
    shortcutHeld[k] = true;
    return true;
  }
  return false;
}
static bool key(uintptr_t u, uint8_t k, bool down, uint16_t repeat,
                uint8_t mods) {
  if (pickerPid && down)
    return true;
  if (menu && down && !repeat && (k == 0xbd || k == 0xbb)) {
    pthread_mutex_lock(&lock);
    panelkey(k);
    pthread_mutex_unlock(&lock);
    return true;
  }
  // PengVIn dispatches each edge to all eligible mods before applying
  // capture to gameplay. Keep Spotify's track keys out of game controls.
  static bool trackHeld[2];
  if (k == 'J' || k == 'L') {
    bool *heldKey = &trackHeld[k == 'L'];
    if (*heldKey) {
      *heldKey = down;
      return true;
    }
    bool assigned = k == 'J' ? assignedJ : assignedL;
    unsigned ctx = mapContext;
    bool driving = ctx & (1u << VEHACCEL);
    bool onFoot = playing && (ctx & (1u << PHONE_AVAILABLE));
    if (down && !repeat && !assigned && !menu && !phone && !phoneContext &&
        !onMap() && (driving || onFoot)) {
      *heldKey = true;
      return true;
    }
  }
  if (gameplayKey(k, down, repeat))
    return true;
  if (combatKey(k, down, repeat))
    return true;
  if (phoneKey(k, down))
    return true;
  if (blockMapMovement(k, down))
    return true;
  if (contextKey(k, down, repeat))
    return true;
  if ((!menu || !down) && mapKey(k, down))
    return true;
  bool panelKey = binds[PANEL][k] || ((mods & PENGVIN_MOD_CTRL) && k == 0x71);
  if (!down && binds[STEER][k])
    keySteer = steering = false;
  if (!down && binds[GRIP][k])
    keyGrip = false;
  if (!down && forwarded[k])
    return forwardAlt(k, false);
  if (!menu && forwardAlt(k, down))
    return true;
  if (!menu && (mapContext & (1u << VEHACCEL)) && binds[STEER][k]) {
    keySteer = down;
    steering = down;
    return true;
  }
  if (!menu && gymActive && binds[GRIP][k]) {
    keyGrip = down;
    grip = down;
    return true;
  }
  if (!menu && gymActive && (binds[LIFT][k] || binds[PUSH][k])) {
    if (down && !repeat)
      effort = true;
    return true;
  }
  if (!panelKey && !menu)
    return false;
  if (down && !repeat) {
    pthread_mutex_lock(&lock);
    if ((panelKey && !edit) || (k == 27 && !edit && !searching)) {
      confirmAction = -1;
      menu = !menu;
      edit = searching = false;
      steering = false;
      mx = my = click = 0;
    } else
      panelkey(k);
    pthread_mutex_unlock(&lock);
  }
  return true;
}
// PengVIn 0x7c (LMB) can show a generic interaction with no pad
// source. Restrict the kick fallback to the paired door prompts.
static bool breakOpenPrompt(void) {
  uintptr_t h, entries;
  uint32_t size, count;
#define READ_D(a, v) read_title((a), (uint8_t *)&(v), sizeof(v))
  if (!api.memory.read || !api.title_base || api.title_image_size < 0x7bc5de0 ||
      !READ_D(api.title_base + 0x7bc5dd8, h) || !h || !READ_D(h, entries) ||
      !entries || !READ_D(h + 8, size) || size != 0x58 ||
      !READ_D(h + 12, count) || count > 64)
    return false;
  bool kick = false, other = false;
  unsigned interact = primary[INTERACTKEY];
  unsigned cap = interact >= 'A' && interact <= 'Z' ? 122 + interact - 'A' : 0;
  for (unsigned i = 0; i < count; ++i) {
    uint32_t row[22];
    if (!READ_D(entries + i * size, row) || row[19] != 1 ||
        row[4] == UINT32_MAX)
      continue;
    if (row[0] == 109)
      kick |= row[2] == 0x76a273f9 && (row[14] & 2);
    else if (row[0] == 127 || (cap && row[0] == cap))
      other = true;
  }
#undef READ_D
  return kick && other;
}
static atomic_bool doorHeld, doorTap;
static bool drivingNow(void) { return (mapContext & (1u << VEHACCEL)) != 0; }
static bool mouse(uintptr_t u, uint8_t b, int dx, int dy, int wheel) {
  if (pickerPid)
    return true;
  contextPoll(b, wheel);
  mapPointerOwner(mapMouseMode() && api.input.window_focused &&
                  api.input.window_focused());
  if (!freePointer)
    sampleFreePointer(&dx, &dy, false);
  unsigned before = atomic_exchange(&previous, b), edge = b & ~before;
  if (doorHeld) {
    doorHeld = (b & 1) != 0;
    return true;
  }
  long radioNow = milliseconds();
  bool radioClick = radioClicks(radioNow, b, edge);
  if (radioScroll(radioNow, wheel) || radioClick)
    return true;
  if (!menu && wheel) {
    unsigned w = wheel > 0 ? 129 : 130;
    if (relay[w] || binds[PANEL][w] ||
        (gymActive && (binds[PUSH][w] || binds[LIFT][w]))) {
      key(0, w, true, 0, 0);
      key(0, w, false, 0, 0);
      return true;
    }
  }
  for (int j = 0; j < 5; j++) {
    unsigned bit = 1u << j;
    if (!(b & bit) && forwarded[124 + j])
      forwardAlt(124 + j, false);
    if (!menu && (edge & bit) && forwardAlt(124 + j, true)) {
      edge &= ~bit;
    }
    if (forwarded[124 + j])
      b &= ~bit;
    if (!menu && (edge & bit) && (binds[PANEL][124 + j]))
      return key(0, 124 + j, true, 0, 0);
  }
  if (menu) {
    pthread_mutex_lock(&lock);
    pointer(dx, dy, edge, wheel);
    pthread_mutex_unlock(&lock);
    return true;
  }
  if (mapMouseMode()) {
    // Consume idle polls too. PengVIn uses the previous poll's consumption
    // to decide whether to feed the next raw counts into its map stick.
    sampleFreePointer(&dx, &dy, (edge & 1) || wheel);
    if (legend)
      return b == before && !wheel;
    steering = false;
    mx = 0;
    // Distinguish a waypoint click from a drag before sending accept.
    static int dragDistance;
    int confirm = firstBind(MAP_CONFIRM);
    if (edge & 1)
      dragDistance = 0;
    if (b & 1)
      dragDistance += abs(dx) + abs(dy);
    mapMotion(dx, dy, (b & 1) && dragDistance > 4, wheel);
    if (binds[MAP_CONFIRM][124] && confirm > 0 && confirm < 124 &&
        ((before | b) & 1)) {
      if ((before & 1) && !(b & 1) && dragDistance <= 4)
        pendingPin = confirm;
      return true;
    }
    return wheel || b == before || dx || dy;
  }
  if (!touchEnabled && phoneContext)
    return true;
  if (phoneContext && phone && touchEnabled) {
    unsigned back = buttonMask(PHONEBACK);
    if ((edge & back) || (wheel && binds[PHONEBACK][wheel > 0 ? 129 : 130])) {
      click = 27;
      return true;
    }
    b &= ~back;
    edge &= ~back;
    if (touch) {
      int k = finger(dx, dy, step, b & 1, edge & 1, wheel);
      if (k)
        click = k;
    } else {
      if (edge & 1)
        click = 13;
      else if (wheel)
        click = wheel > 0 ? 38 : 40;
      mx += dx;
      my += dy;
    }
    return true;
  }
  if (gymActive) {
    steering = false;
    mx = 0;
    unsigned tap = buttonMask(PUSH) | buttonMask(LIFT);
    liftMouse(((b & buttonMask(GRIP)) || keyGrip ? 2 : 0) | (b & tap ? 1 : 0),
              edge & tap ? 1 : 0, dy);
    cardioMove(dx, dy);
    return true;
  }
  if ((edge & 1) && !drivingNow() && !onMap() && !hostMap && !hot &&
      !radioActive(radioNow) && api.natives.invoke && breakOpenPrompt()) {
    doorHeld = doorTap = true;
    return true;
  }
  steering = drivingNow() && (keySteer || (b & buttonMask(STEER)));
  if (steering)
    mx += dx;
  else
    mx = 0;
  return steering;
}
static bool sendkey(int k, bool down) {
  return api.input_ext.inject_key(api.input_ext.ctx, k, down);
}
static void change(int *old, int next) {
  if (*old == next)
    return;
  if (*old && !sendkey(*old, false))
    return;
  *old = next && sendkey(next, true) ? next : 0;
}
static void reset(void) {
  doorHeld = doorTap = false;
  hornRestore();
  if (atomic_exchange(&scopeHeld, 0))
    pairedEvent(0x300d, 11, 0.f);
  phoneContext = false;
  for (int i = 1; i < 256; i++)
    if (phoneHeld[i])
      phoneKey(i, false);
  mapPointerOwner(false);
  requested = 0;
  radioOwned = 0;
  footStart = nextUntil = previousUntil = 0;
  settingsStart = 0;
  for (int i = 0; i < 256; i++)
    previousOwned[i] = mapBlocked[i] = shortcutHeld[i] = false;
  digitPending = false;
  for (int i = 1; i < 256; i++)
    if (forwarded[i])
      forwardAlt(i, false);
  keyGrip = keySteer = false;
  dropGrip();
  gymActive = false;
  for (int j = 0; j < 256; j++)
    if (locationHeld[j])
      mapKey(j, false);
  pendingPin = 0;
  change(&mapHeld, 0);
  linger = 0;
  change(&turn, 0);
  change(&held, 0);
  steering = phone = menu = false;
  previous = mx = my = click = 0;
  watch(false);
  gap = left = 0;
  steer(false, 0, 0.5f);
}
static void tick(uintptr_t u, uint32_t frame, double dt, bool ready) {
  if (!api.input.window_focused()) {
    reset();
    return;
  }
  pollPicker();
  if (touch) {
    bool seeing = watch(touchEnabled && phoneContext);
    if (phone != seeing) {
      click = mx = my = 0;
      phone = seeing;
    }
    if (phone && touchEnabled && !menu) {
      int keycode = finger(0, 0, step, previous & 1 & ~buttonMask(PHONEBACK), false, 0);
      if (keycode)
        click = keycode;
    }
  }
  if (mapHeld && ((pinTime -= dt) <= 0 || !onMap()))
    change(&mapHeld, 0);
  int pin = atomic_exchange(&pendingPin, 0);
  if (pin && onMap() && !menu) {
    change(&mapHeld, pin);
    pinTime = .06;
  }
  if (ready)
    mapRetry(milliseconds());
  if (ready) hornTick();
  if (ready && (atomic_exchange(&doorTap, false) ||
                (doorHeld && breakOpenPrompt())) &&
      !menu && !phoneContext && !onMap() && !drivingNow())
    control("INPUT_MELEE_ATTACK_HOLD_ON", 1.f);
  if (ready && atomic_exchange(&digitPending, false) && !menu &&
      keypadContext(mapContext)) {
    control("INPUT_CONTEXT", 1.f);
    control("INPUT_MINIGAME_ACTION", 1.f);
  }
  liftTick(dt);
  long now = milliseconds();
  if (now < previousUntil && radioActive(now))
    controlId(0xb8cf12de, 1.f);
  if (now < nextUntil && radioActive(now))
    control("INPUT_HUD_QUICK_SELECT_AUDIO_SELECTION_NEXT", 1.f);
  int axis = radioAxis;
  if (axis && !menu && !phone)
    controlId(axis > 0 ? 0x69cf4b1f : 0x7e8db55c, 1.f);
  if (hot && !menu && !phone && ringMask) {
    float x, y;
    ringAxes(ringMask, &x, &y);
    controlId(0xf742c141, x);
    controlId(0xd155cccb, y);
  }
  bool nav = phone && touchEnabled && !menu;
  int dir =
      steer(!nav && steering, nav ? 0 : atomic_exchange(&mx, 0), level * 0.1f);
  change(&turn, dir < 0   ? firstBind(LEFTKEY)
                : dir > 0 ? firstBind(RIGHTKEY)
                          : 0);
  if (!nav) {
    change(&held, 0);
    left = gap = 0;
    return;
  }
  if (held) {
    left -= dt;
    if (left <= 0) {
      change(&held, 0);
      gap = 0.05;
    }
    return;
  }
  if ((gap -= dt) > 0)
    return;
  int k = atomic_exchange(&click, 0);
  int x = mx, y = my;
  if (!k && (abs(x) >= step || abs(y) >= step)) {
    k = abs(x) > abs(y) ? (x < 0 ? 37 : 39) : (y < 0 ? 38 : 40);
    mx = my = 0;
  }
  if (k) {
    change(&held, k);
    left = 0.05;
  }
}
static void stop(uintptr_t u) {
  meterEnd();
  stopPicker();
  reset();
  detach();
}
bool pengvin_mod_entry(const pengvin_host_api_t *host,
                       pengvin_mod_callbacks_t *cb) {
  if (!host || !cb || host->abi_version != 1 ||
      host->size < offsetof(pengvin_host_api_t, http) + sizeof api.http ||
      !host->input_ext.inject_key || !host->input.window_focused ||
      !host->toast)
    return false;
  memset(&api, 0, sizeof api);
  memcpy(&api, host, host->size < sizeof api ? host->size : sizeof api);
  loadprofile();
  snapshot();
  for (int i = 0; i < 4; i++)
    snprintf(cue[i], 24, "%s",
             primary[dirs[i]] ? label(primary[dirs[i]]) : "-");
  touch = install_phone();
  if (!install_map() && api.title_base)
    fprintf(stderr, "JF map mouse unavailable on this build\n");
  if (api.title_base && !installRingPrompt())
    fprintf(stderr,
            "JF stock ring prompt suppression unavailable on this build\n");
  *cb = (pengvin_mod_callbacks_t){.size = sizeof *cb,
                                  .overlay = overlay,
                                  .on_key = key,
                                  .on_mouse = mouse,
                                  .tick = tick,
                                  .shutdown = stop};
  return true;
}
