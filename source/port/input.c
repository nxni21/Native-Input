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
#include "diagnostics.h"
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
// Viewfinder and phone grid share the shutter. Only the grid offers entry.
static bool cameraView(unsigned ctx) {
  return !menu && !onMap() && (ctx & (1u<<SHUTTER)) &&
         !((ctx & (1u<<VIEWENTER)) && (ctx & (1u<<PHONEOPEN)));
}
static int filterQueue;
static unsigned filterPad;
static long filterDeadline;
static void filterPoll(bool camera, int wheel, long now, bool (*send)(unsigned,unsigned,float)) {
  if (!camera) filterQueue = 0;
  if (filterPad && (!camera || now >= filterDeadline)) {
    send(filterPad,11,0);
    filterPad = 0;
    filterDeadline = now + 25;
  }
  if (!camera) return;
  if (wheel) filterQueue = fmax(-8,fmin(8,filterQueue + (wheel>0 ? 1 : -1)));
  if (!filterPad && filterQueue && now >= filterDeadline) {
    unsigned pad = filterQueue>0 ? 0x3003 : 0x3001;
    if (send(pad,7,1)) {
      filterPad=pad;
      filterDeadline=now+55;
    }
    filterQueue += filterQueue>0 ? -1 : 1;
  }
}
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
  if (down && (k==38 || k==40) && cameraView(mapContext)) {
    button = k==38 ? 0x3000 : 0x3002;
    if (!pairedEvent(button,7,1)) return false;
    phoneHeld[k]=button;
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
static bool interactionPair(unsigned picture);
static atomic_long usedItemAt, beerUntil;
static atomic_bool bottleHand;
static atomic_int shopRelay[256], beerHeld;
static atomic_bool focusPending, motorcycle;
static atomic_int bikeRelay[256];
static void releaseBike(void);
// PengVIn SDK vehicles.rs, VehicleCategory::Motorcycles (title 1.0.2.1).
// The player-level bike predicate can stay false even while riding.
static bool motorcycleModel(uint64_t model) {
  switch (model) {
  case 0x64C00B97DCD65192ULL: // aphid
  case 0xBBE573F0B7DA49A8ULL: // double
  case 0xC63881012176A9D4ULL: // enduro
  case 0x94A0AD092C470C9DULL: // avarus
  case 0x502184DCCEADEC47ULL: // manchez
  case 0x10D323D555AC74DBULL: // sanchez
  case 0x736D06980A834213ULL: // carbonrs
  case 0xA4E829B7E368EF47ULL: // nimbe
  case 0x074C429DDE950BC5ULL: // sfb1000
  case 0x303FCE14BF767611ULL: // alvinov1
  case 0x87B6C9B709DD0B2FULL: // esskey
  case 0x3E6C5CF47EB6609DULL: // lectro
  case 0x036FE6FD0A3959A0ULL: // pulsebike
  case 0x5CC62112F58B4E42ULL: // ragno
  case 0xC7F646CD87F9A2F4ULL: // fcr
  case 0x0664E3ECEF2012C2ULL: // cliffhanger
  case 0xA31EFFE428B7274CULL: // nightblade2
  case 0x9E726DFFC8D22DECULL: // sovereign107
  case 0xABC6A0AF403D7B74ULL: // zombieb
    return true;
  default:
    break;
  }
  uint64_t bike[4]={};
  return model && hornCall(0xDEDA33888CCE42E0ULL,&model,1,bike) && (bike[0]&255);
}
// Cars and bicycles report both HORN and PUSHBIKE_FRONT_BRAKE. Match
// PengVIn lobo-claus ride.rs by checking the actual vehicle's left pedal.
static void bikePoll(long now) {
  static long next;
  bool riding = mapContext & (1u << VEHACCEL);
  if (riding && now < next) return;
  next = riding ? now + 150 : 0;
  uint64_t ped[4]={}, vehicle[4]={}, index[4]={};
  static uint64_t lastModel;
  uint64_t model[4]={};
  bool found=false, motor=false;
  if (riding && hornCall(0x6471F11FF69D8A77ULL,NULL,0,ped) && ped[0] &&
      hornCall(0xE5D157829F6B52FEULL,ped,3,vehicle) && vehicle[0]) {
    vehicle[2]=action_id("pedal_l");
    found=hornCall(0x3893EDB145357016ULL,vehicle,3,index) && (int32_t)index[0]>=0;
    if (!found && hornCall(0x6DEF2C9A2589560CULL,vehicle,2,model))
      motor=motorcycleModel(model[0]);
  }
  if (model[0]!=lastModel) {
    diag("ride model=%016llx motorcycle=%d\n",(unsigned long long)model[0],motor);
    lastModel=model[0];
  }
  bool wasPedal=atomic_exchange(&pedalBike,found);
  bool wasMotor=atomic_exchange(&motorcycle,motor);
  if (wasPedal!=found || wasMotor!=motor) {
    if (wasPedal || wasMotor) releaseBike();
    diag("vehicle pedal=%d motorcycle=%d\n",found,motor);
  }
}
static void releaseBike(void) {
  for (int i=1;i<256;i++) {
    int k=atomic_exchange(&bikeRelay[i],0);
    if (k) api.input_ext.inject_key(api.input_ext.ctx,k,false);
  }
}
static bool shopMenu(unsigned ctx) {
  return (ctx & (1u << GAMEOK)) && (ctx & (1u << GAMEUP)) &&
         !(ctx & ((1u << PLAY)|(1u << FRONTOK)|(1u << MAPMOVE)|(1u << MAPOK)|(1u << PHONEOPEN)));
}
static bool promptMatch(unsigned picture, bool pair);
static bool arrowRelay(unsigned k, bool down) {
  if (k != 38 && k != 40) return false;
  int out = shopRelay[k];
  if (out) {
    if (!down) {
      shopRelay[k] = 0;
      api.input_ext.inject_key(api.input_ext.ctx, out, false);
    }
    return true;
  }
  if (!down || !shopMenu(mapContext) || menu || phone || phoneContext || onMap()) return false;
  out = primary[k == 38 ? FORWARD : BACK];
  if (out <= 0 || out == 38 || out == 40 || !api.input_ext.inject_key ||
      !api.input_ext.inject_key(api.input_ext.ctx, out, true)) return false;
  shopRelay[k] = out;
  return true;
}
static bool gameplayKey(unsigned k, bool down, unsigned repeat) {
  if (bikeRelay[k]) {
    if (!down) {
      int target=atomic_exchange(&bikeRelay[k],0);
      if (target) api.input_ext.inject_key(api.input_ext.ctx,target,false);
    }
    return true;
  }
  if (arrowRelay(k, down)) return true;
  if (!down && beerHeld == (int)k) beerHeld = 0;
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
  if (driving && !shopMenu(ctx) && (k == 33 || k == 34)) {
    shortcutHeld[k] = true;
    return true;
  }
  if (driving && (cycling(ctx) || motorcycle) && api.input_ext.inject_key) {
    // Respect bicycle sprint remaps. Motorcycles simply exchange the modifiers.
    bool swap = motorcycle ? (k==16 || k==160) :
                (binds[BIKEFAST][k] || (k==160 && binds[BIKEFAST][16]));
    int out = swap ? 162 :
              (k==17 || k==162) ? 160 : 0;
    if (out && out!=k && api.input_ext.inject_key(api.input_ext.ctx,out,true)) {
      bikeRelay[k]=out;
      if (motorcycle) diag("motorcycle swap vk=%u to=%d\n",k,out);
      return true;
    }
  }
  if ((foot || driving) && binds[FOCUSKEY][k] && api.memory.read) {
    shortcutHeld[k]=true;
    focusPending=true;
    return true;
  }
  // The generic interaction label is shared with doors. Only take the
  // held-item prompt when its own key cap is live.
  if (foot && binds[TAKEBEER][k]) {
    unsigned item = primary[USEITEM];
    if (item >= 'A' && item <= 'Z' && promptMatch(122 + item - 'A', false)) {
      beerHeld = k;
      usedItemAt = milliseconds();
      beerUntil = usedItemAt + 100;
      shortcutHeld[k] = true;
      diag("interaction=take_item camera_suppressed=%d\n", binds[POVKEY][k]);
      return true;
    }
  }
  if (binds[USEITEM][k] && k >= 'A' && k <= 'Z' &&
      interactionPair(122 + k - 'A'))
    usedItemAt = milliseconds();
  if (binds[DIGITKEY][k] || binds[INTERACTKEY][k]) {
    if (!driving && !foot)
      diag("JF digit candidate ctx=%x keypad=%d\n", ctx, keypadContext(ctx));
    if (keypadContext(ctx)) {
      if (binds[DIGITKEY][k])
        digitPending = true;
      shortcutHeld[k] = true;
      return true;
    }
  }
  // PengVIn translates held arrows into D-pad state independently of F2.
  if ((foot && (k == 38 || k == 39 || k == 40)) ||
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
  if (!menu && !phone && !repeat && down && (binds[PAUSEKEY][k] || binds[FRONTSELECT][k]))
    diag("frontend action=%s context=%x\n", binds[PAUSEKEY][k] ? "pause" : "accept", (unsigned)mapContext);
  if ((k==38 || k==40) && (phoneHeld[k] || cameraView(mapContext)))
    return phoneKey(k,down);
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
  if (!menu && gymActive && weightMode && binds[GRIP][k]) {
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
      diag("editor open=%d restart_needed=%d\n", menu, restartNeeded());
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
// source. A generic click alone does not identify a door or held item.
static bool promptMatch(unsigned picture, bool pair) {
  uintptr_t h, entries;
  uint32_t size, count;
#define READ_D(a, v) read_title((a), (uint8_t *)&(v), sizeof(v))
  if (!api.memory.read || !api.title_base || api.title_image_size < 0x7bc5de0 ||
      !READ_D(api.title_base + 0x7bc5dd8, h) || !h || !READ_D(h, entries) ||
      !entries || !READ_D(h + 8, size) || size != 0x58 ||
      !READ_D(h + 12, count) || count > 64)
    return false;
  bool action = false, other = false;
  unsigned interact = primary[INTERACTKEY];
  unsigned cap = interact >= 'A' && interact <= 'Z' ? 122 + interact - 'A' : 0;
  for (unsigned i = 0; i < count; ++i) {
    uint32_t row[22];
    if (!READ_D(entries + i * size, row) || row[19] != 1 ||
        row[4] == UINT32_MAX)
      continue;
    if (row[0] == picture)
      action |= row[2] == 0x76a273f9 && (row[14] & 2);
    else if (row[0] == 127 || (cap && row[0] == cap))
      other = true;
  }
#undef READ_D
  return action && (!pair || other);
}
static bool interactionPair(unsigned picture) {
  return promptMatch(picture, true);
}
// Read hand attachments on the script tick only. The prompt key alone
// cannot distinguish a door kick from throwing a carried object.
static void pollHands(long now) {
  static long last;
  if (now - last < 65) return;
  last = now;
  bottleHand = false;
  if (!mapGameplay(mapContext) || (mapContext & (1u << VEHACCEL)) ||
      !promptMatch(109, false)) return;
  uint64_t ped[4] = {}, obj[4] = {};
  if (!hornCall(0x6471F11FF69D8A77ULL, NULL, 0, ped) || !ped[0]) return;
  bool left = hornCall(0xECDA45FE2912BC38ULL, ped, 2, obj) && obj[0];
  bool right = hornCall(0x562E4C2A72A20A2FULL, ped, 2, obj) && obj[0];
  bottleHand = left || right;
}
// The Drop + Throw pair uses the same generic action and key caps as
// Snap gun + Break open. Never send melee while aiming or using a drink.
static bool throwing(unsigned buttons, long now) {
  long used = usedItemAt;
  if ((used && now >= used && now - used < 15000) ||
      (buttons & buttonMask(AIMKEY)))
    return true;
  if (api.input.is_key_down)
    for (unsigned k = 1; k < 124; k++)
      if (binds[AIMKEY][k] && api.input.is_key_down(k))
        return true;
  return false;
}
static atomic_bool throwHeld;
static atomic_long throwUntil;
static void releaseThrow(void) {
  if (atomic_exchange(&throwUntil, 0))
    pairedEvent(0x300c, 3, 0.f);
}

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
  if (throwHeld) {
    // End the trigger pulse even if the mouse button remains held as
    // the item disappears. Do not carry it into normal weapon fire.
    if (!(b & 1) || menu || phoneContext || milliseconds() >= throwUntil)
      releaseThrow();
    if (!(b & 1)) {
      throwHeld = false;
      return true;
    }
  }
  long radioNow = milliseconds();
  bool camera = cameraView(mapContext);
  filterPoll(camera,wheel,radioNow,pairedEvent);
  if (camera && wheel) return true;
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
    liftMouse((weightMode && ((b & buttonMask(GRIP)) || keyGrip) ? 2 : 0) | (b & tap ? 1 : 0),
              edge & tap ? 1 : 0, dy);
    cardioMove(dx, dy);
    return true;
  }
  if ((edge & 1) && !drivingNow() && !onMap() && !hostMap && !hot &&
      !radioActive(radioNow) && promptMatch(109, false)) {
    bool pair = interactionPair(109);
    diag("interaction=click paired=%d hand=%d aim_or_use=%d\n", pair, bottleHand, throwing(b, radioNow));
    if (pair || bottleHand || throwing(b, radioNow)) {
      // Send the right trigger once. Let motion through while held.
      throwHeld = pairedEvent(0x300c, 3, 1.f);
      diag("interaction=throw trigger_sent=%d ctx=%x\n", throwHeld, (unsigned)mapContext);
      if (throwHeld) throwUntil = radioNow + 90;
      return throwHeld;
    }
    // Generic clicks belong to RICO, including zoom, dance and intimidate.
    return false;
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
// RICO maps Focus to a simultaneous LS + RS click. Release both before
// accepting the next press, even if the key was tapped between ticks.
typedef bool (*FocusSend)(unsigned,unsigned,float);
static long focusUntil;
static void focusTick(long now, bool cancel, FocusSend send) {
  if (cancel) focusPending=false;
  if (focusUntil) {
    if (cancel || now>=focusUntil) {
      if (!scopeHeld) send(0x300d,11,0);
      send(0x300a,11,0);
      focusUntil=0;
    }
    return;
  }
  if (cancel || !atomic_exchange(&focusPending,false)) return;
  bool left=send(0x300a,7,1);
  bool right=left && (scopeHeld || send(0x300d,7,1));
  if (right) focusUntil=now+65;
  else if (left) send(0x300a,11,0);
  diag("focus chord left=%d right=%d ctx=%x\n",left,right,(unsigned)mapContext);
}
static void reset(void) {
  focusTick(0,true,pairedEvent);
  releaseBike();
  pedalBike=motorcycle=false;
  filterPoll(false,0,0,pairedEvent);
  throwHeld = false;
  releaseThrow();
  usedItemAt = beerUntil = beerHeld = 0;
  bottleHand = false;
  arrowRelay(38, false);
  arrowRelay(40, false);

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
  static long nextStatus;
  static unsigned lastStatus;
  long statusTime = milliseconds();
  focusTick(statusTime,!ready || menu || phone || onMap(),pairedEvent);
  if (statusTime >= nextStatus) {
    unsigned state = (phoneContext | (gymActive << 1) | (onMap() << 2) |
                      (steering << 3) | (hot << 4) | (radioActive(statusTime) << 5) |
                      (touchEnabled << 6) | (cursorMode << 7) | (ready << 8) |
                      (!!(mapContext & (1u << VEHACCEL)) << 9));
    if (state != lastStatus)
      diag("ctx=%x phone=%d gym=%d map=%d steer=%d lockpick=%d radio=%d touch=%d cursor=%d ready=%d vehicle=%d\n",
           (unsigned)mapContext, phoneContext, gymActive, onMap(), steering, hot,
           radioActive(statusTime), touchEnabled, cursorMode, ready, !!(state & 512));
    lastStatus = state;
    nextStatus = statusTime + 250;
  }
  if (!shopMenu(mapContext)) {
    arrowRelay(38, false);
    arrowRelay(40, false);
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
  if (ready) {
    long now = milliseconds();
    bikePoll(now);

    pollHands(now);
    static unsigned lastDrive;
    unsigned drive = (mapContext & (1u << VEHACCEL)) ?
        (1 | (cycling(mapContext) << 1) | (hornDown(FORWARD) << 2) |
         (hornDown(HORNKEY) << 3) | (hornDown(BOOSTKEY) << 4)) : 0;
    if (drive != lastDrive && ((drive | lastDrive) & 24))
      diag("drive ctx=%x cycle=%d throttle=%d horn=%d boost=%d\n", (unsigned)mapContext,
           !!(drive & 2), !!(drive & 4), !!(drive & 8), !!(drive & 16));
    lastDrive = drive;
    if (!cycling(mapContext) && !motorcycle) hornTick();
    else if (hornState.vehicle[0]) hornRestore();
    if ((beerHeld || now < beerUntil) && !menu && !phone && mapGameplay(mapContext)) {
      controlId(0x7e29e406, 1.f);
      uint64_t args[] = {0, action_id("INPUT_SWITCH_CAMERA"), 1}, out[4] = {};
      hornCall(0xF863094301664992ULL, args, 3, out);
    }
  }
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
  diag("shutdown complete\n");
  diagClose();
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
  diagOpen();
  loadprofile();
  snapshot();
  diag("build=2.6.0\n");
  diag("profile=%s rows=%d actions=%d safe=%d mismatch=%d\n",
       !savedRows ? "missing" : strstr(path, "/keys.txt") ? "legacy" : "native",
       savedRows, count, safe, profileMismatch());
  diag("bindings: horn_boost_overlap=%d steering_mouse4=%d phone_middle=%d\n",
       primary[HORNKEY] && binds[BOOSTKEY][primary[HORNKEY]], binds[STEER][127],
       binds[USEPHONE][126]);
  if (!savedRows || profileMismatch()) {
    if (!savedRows) binds[PANEL][0x71] = true;
    else strcpy(info, "RICO profile mismatch. Select the Native Input file in PengVIn and restart.");
    api.toast(api.ctx, (pengvin_utf8_t){(const uint8_t *)info, strlen(info)}, 10000);
  }
  for (int i = 0; i < 4; i++)
    snprintf(cue[i], 24, "%s",
             primary[dirs[i]] ? label(primary[dirs[i]]) : "-");
  touch = install_phone();
  bool mapInstalled = install_map();
  bool ringInstalled = api.title_base && installRingPrompt();
  diag("hooks phone=%d map=%d ring=%d native_api=%d\n",
       touch, mapInstalled, ringInstalled, !!api.natives.invoke);
  *cb = (pengvin_mod_callbacks_t){.size = sizeof *cb,
                                  .overlay = overlay,
                                  .on_key = key,
                                  .on_mouse = mouse,
                                  .tick = tick,
                                  .shutdown = stop};
  return true;
}
