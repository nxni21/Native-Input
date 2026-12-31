// Read RICO's action contexts on the input poll, including while scripts pause.
enum Context {
  PLAY,
  MAPMOVE,
  MAPOK,
  FRONTOK,
  FRONTBACK,
  GAMEOK,
  FRONTUP,
  FRONTDOWN,
  CURSOROK,
  HOTX,
  HOTY,
  VEHACCEL,
  RADIOAXIS,
  WEAPON_TAB,
  SELECT_WHEEL,
  SLOT_NEXT,
  SLOT_PREV,
  MAPINPUT,
  PHONEOPEN,
  GAMEUP,
  SHUTTER,
  VIEWENTER,
  PHONE_AVAILABLE,
  MINI_ACTION, MINI_QUIT, CONTEXT_ACTION,
  BIKEBRAKE, CARHORN, FOCUS_EXIT, INSPECT_ZOOM, NCTX
};
static const uint32_t idsCtx[NCTX] = {
    0x8fd015d8, 0x6140af6c, 0x8dddc16e, 0xc7b5340a, 0x156f7119,
    0x43dbf61f, 0x6319db71, 0x05ca7c52, 0x9d2aea88, 0xf742c141,
    0xd155cccb, 0x5b9fd4e2, 0x69cf4b1f, 0x7bf44e8b, 0x77e56fb3,
    0xe71f89b8, 0x93d6723f, 0xe31c6a41, 0x8f87bfd6, 0x911cb09e,
    0x1f65ae1c, 0x5e2d66cd, 0x4cf871d0, 0xaabdb7de, 0xe9094ba0, 0xb73bca77, 0x585e942d, 0x63a0d258, 0x264c5a8e, 0x779197fd};
static atomic_bool pedalBike;
static bool cycling(unsigned ctx) {
  return pedalBike && (ctx & (1u << VEHACCEL));
}
#define GET(a, v) read_title((a), (uint8_t *)&(v), sizeof(v))
#define BIT(i) (1u << (i))
// Match JF phone_out. Zoom and the painted phone layer can outlive
// navigation. The app grid exposes both shutter and viewfinder entry.
static bool phoneMenu(unsigned ctx) {
  return (ctx & BIT(PHONEOPEN)) && (ctx & BIT(GAMEUP)) &&
         (!(ctx & BIT(SHUTTER)) || (ctx & BIT(VIEWENTER)));
}
static unsigned contexts(void) {
  static uintptr_t table, slot[NCTX];
  static uint32_t count;
  uintptr_t a;
  uint32_t n;
  if (!api.title_base || !api.memory.read || api.title_image_size < 0xab7b118 ||
      !GET(api.title_base + 0xab77bd8, a) || !a ||
      !GET(api.title_base + 0xab77bd4, n) || !n || n > 0x4000)
    return 0;
  if (a != table || n != count) {
    table = 0;
    memset(slot, 0, sizeof slot);
    for (unsigned i = 0; i < n; i++) {
      uintptr_t row = a + i * 0x160;
      uint32_t id;
      if (!GET(row + 0x128, id))
        return 0;
      for (int j = 0; j < NCTX; j++)
        if (!slot[j] && id == idsCtx[j])
          slot[j] = row;
    }
    table = a;
    count = n;
  }
  unsigned bits = 0;
  for (int j = 0; j < NCTX; j++) {
    uint32_t flags;
    if (slot[j] && GET(slot[j] + 0x158, flags) && (flags & 2))
      bits |= BIT(j);
  }
  return bits;
}
// Same paired device and Win64 event layout as RICO keyboard_events.rs.
typedef struct {
  uint32_t source, kind, extra;
  float value;
} PadEvent;
static bool pairedEvent(unsigned button, unsigned kind, float value) {
  uintptr_t b = api.title_base, p, node, obj, fn;
  uint8_t connected, sig[16];
  if (!b || !api.memory.read || api.title_image_size < 0xab7b118 ||
      !GET(b + 0x9ab213c, connected) || connected != 1 ||
      !GET(b + 0x9ab14d0, p) || !p || !GET(p + 8, node) || !node ||
      !GET(node, obj) || !obj || !GET(node + 8, fn) || fn != b + 0x41c94d0 ||
      !GET(fn, sig) ||
      memcmp(sig,
             "\x56\x57\x53\x48\x83\xec\x20\x48\x8d\x71\x08\x48\x89\xcb\x48\x89",
             16))
    return false;
  PadEvent e = {(button << 8) | 1, kind, 0, value};
  ((void(__attribute__((ms_abi)) *)(uintptr_t, const PadEvent *))fn)(obj, &e);
  return true;
}
static atomic_long requested, directMapRequest;
static atomic_uint mapContext;
static bool movementKey(unsigned k) {
  return binds[FORWARD][k] || binds[BACK][k] || binds[LEFTKEY][k] ||
         binds[RIGHTKEY][k];
}
static bool mapGameplay(unsigned ctx) {
  return (ctx & BIT(PLAY)) &&
         !(ctx & (BIT(MAPMOVE) | BIT(MAPOK) | BIT(HOTX) | BIT(WEAPON_TAB) |
                  BIT(SLOT_NEXT) | BIT(SLOT_PREV)));
}
static atomic_bool playing;
static atomic_bool moving[256];
static const int dirs[] = {FORWARD, LEFTKEY, BACK, RIGHTKEY};
// RICO also converts raw wheel events to station/item keys. Own the
// notch only during a held vehicle radio menu, and pulse right-stick Y.
static atomic_long settingsStart, footStart, nextUntil;
static atomic_uint radioOwned;
static atomic_bool carMenu;
static atomic_int radioAxis;
static int radioPending;
static long radioEnd, radioNext;
static int radioStep(int wheel) {
  unsigned k = wheel > 0 ? 129 : 130;
  return (int)binds[RADIOUP][k] - (int)binds[RADIODOWN][k];
}
static bool radioActive(long now) {
  long vehicle = settingsStart, foot = footStart;
  return !menu && !phone && !onMap() &&
         ((vehicle && now - vehicle >= 175 && carMenu) ||
          (foot && now - foot >= 175));
}
static atomic_long previousUntil;
static atomic_bool previousOwned[256];
static bool vehiclePrevious(unsigned k, bool down, unsigned repeat) {
  if (!down)
    return atomic_exchange(&previousOwned[k], false);
  if (previousOwned[k])
    return true;
  long now = milliseconds();
  if (repeat || !binds[RADIOPREV][k] || !radioActive(now))
    return false;
  // The same key can open the weapon wheel. Only forward the menu action,
  // and own its release even when the player releases the menu key first.
  previousOwned[k] = true;
  previousUntil = now + 90;
  return true;
}
// Mouse edges arrive separately from the keyboard callback. Keep the click
// consumed through release even when the menu key is released first.
static bool radioClicks(long now, unsigned buttons, unsigned edge) {
  unsigned owned = radioOwned;
  unsigned held = owned & buttons;
  if (radioActive(now)) {
    unsigned prev = buttonMask(RADIOPREV) | buttonMask(STATIONPREV);
    unsigned next = buttonMask(RADIONEXT);
    unsigned pressed = edge & (prev | next);
    held |= pressed;
    if (pressed & prev) {
      previousUntil = now + 90;
      nextUntil = 0;
    } else if (pressed & next) {
      nextUntil = now + 90;
      previousUntil = 0;
    }
  }
  radioOwned = held;
  return owned || held;
}
static bool radioScroll(long now, int wheel) {
  bool active = radioActive(now);
  if (!active) {
    nextUntil = previousUntil = 0;
    radioPending = 0;
    radioNext = 0;
  }
  if (radioAxis && (!active || now >= radioEnd)) {
    pairedEvent(0x3013, 3, 0);
    radioAxis = 0;
  }
  if (!active)
    return false;
  if (wheel) {
    radioPending += radioStep(wheel);
    if (radioPending > 4)
      radioPending = 4;
    if (radioPending < -4)
      radioPending = -4;
  }
  if (radioPending && now >= radioNext) {
    int step = radioPending > 0 ? 1 : -1;
    radioPending -= step;
    radioAxis = step;
    pairedEvent(0x3013, 3, -step);
    radioEnd = now + 90;
    radioNext = now + 160;
  }
  return wheel != 0;
}
// RICO sight_key uses the paired right stick click when aiming on foot.
// Match releases even if aim ends or a menu opens before key-up.
static atomic_int scopeHeld;
static bool combatKey(unsigned k, bool down, unsigned repeat) {
  if (scopeHeld == (int)k && k) {
    if (!down) {
      pairedEvent(0x300d, 11, 0.f);
      scopeHeld = 0;
    }
    return true;
  }
  unsigned ctx = mapContext;
  if (!down || repeat || menu || phone || phoneContext || onMap() ||
      gymActive || settingsStart || footStart ||
      (ctx & (BIT(MAPMOVE) | BIT(MAPOK) | BIT(VEHACCEL))))
    return false;
  if (binds[SCOPEKEY][k] && playing && !scopeHeld) {
    bool aim = !!(previous & buttonMask(AIMKEY));
    if (!aim && api.input.is_key_down)
      for (int j = 1; j < 256; j++)
        if (binds[AIMKEY][j] && api.input.is_key_down(j)) {
          aim = true;
          break;
        }
    if (aim && pairedEvent(0x300d, 7, 1.f)) {
      scopeHeld = k;
      return true;
    }
  }
  return false;
}
static bool contextKey(unsigned k, bool down, unsigned repeat) {
  if (vehiclePrevious(k, down, repeat))
    return true;
  if (binds[FOOTMENU][k] && !repeat)
    footStart = down && !menu && !phone ? milliseconds() : 0;
  if (binds[VEHSETTINGS][k] && !repeat)
    settingsStart = down && !menu && !phone ? milliseconds() : 0;
  if (!down && atomic_exchange(&moving[k], false))
    return true;
  if (!down)
    return false;
  if (!repeat) {
    if (!menu && !phone && playing && !onMap() && binds[OPENMAP][k]) {
      long idle = 0;
      if (!atomic_compare_exchange_strong(&requested, &idle, milliseconds()))
        return false; // Preserve manual taps without resetting the retry timer.
      diag("JF map request context=%x\n",
              (unsigned)mapContext);
    } else if (!movementKey(k))
      requested = 0;
  }
  if (hot && !menu && !phone)
    for (int i = 0; i < 4; i++)
      if (binds[dirs[i]][k]) {
        moving[k] = true;
        return true;
      }
  return false;
}
static void ringAxes(unsigned mask, float *x, float *y) {
  *x = !!(mask & 8) - !!(mask & 2);
  *y = !!(mask & 4) - !!(mask & 1);
  if (*x && *y) {
    *x *= .70710678f;
    *y *= .70710678f;
  }
}
// Let RICO process the tap first. Alternate paired View and native INPUT_MAP.
// Keep paired events on the input poll so release also runs during pause.
// A press can precede or fail to produce a camera update. Only map.h owns
// mapSeen.
static atomic_long mapPressAt;
static bool useView(unsigned ctx, unsigned pulse) {
  return (!directMapRequest || directMapRequest!=requested) && (ctx & BIT(MAPINPUT)) && (pulse == 1 || pulse == 3);
}
static unsigned mapPulse(unsigned ctx, long age) {
  if (!mapGameplay(ctx) || age < 45 || age >= 1085)
    return 0;
  if (age < 130)
    return 1;
  if (age >= 500 && age < 585)
    return 2;
  return age >= 1000 ? 3 : 0;
}
static void mapViewPoll(unsigned ctx, long now,
                        bool (*send)(unsigned, unsigned, float)) {
  static long lastStart, release;
  static unsigned lastPulse;
  long start = requested;
  unsigned pulse = start ? mapPulse(ctx, now - start) : 0;
  bool eligible = useView(ctx, pulse) && !menu && !phone && !onMap() &&
                  (mapPressAt < start || now - mapPressAt >= 350);
  if (release) {
    if (eligible && start == lastStart && pulse == lastPulse && now < release)
      return;
    send(0x300e, 11, 0.f);
    release = 0;
    return;
  }
  if (!eligible || (start == lastStart && pulse == lastPulse))
    return;
  lastStart = start;
  lastPulse = pulse;
  uint32_t source = 0;
  if (api.title_base && api.memory.read && api.title_image_size >= 0xab7b118)
    GET(api.title_base + 0xab7b114, source);
  bool sent = send(0x300e, 7, 1.f);
  if (sent)
    release = now + 65;
  diag("JF map View retry=%u source=%x sent=%d elapsed=%ld\n", pulse,
          source, sent, now - start);
}
static void mapRetry(long now) {
  static long previousRequest;
  static unsigned lastPulse;
  long start = requested;
  if (!start || menu || phone || onMap())
    return;
  unsigned ctx = mapContext;
  if (!mapGameplay(ctx))
    return;
  static long observed;
  static bool reported;
  if (observed != start) {
    observed = start;
    reported = false;
  }
  if (!reported && api.natives.invoke) {
    uint64_t args[] = {0, idsCtx[MAPINPUT]}, result[4] = {0};
    if (api.natives.invoke(0x6A8DA5B50C5DE432ULL, args, 2, result, 4) &&
        result[0]) {
      diag("JF map INPUT_MAP pressed elapsed=%ld context=%x\n",
              now - start, ctx);
      reported = true;
      mapPressAt = now;
    }
  }
  unsigned pulse = mapPulse(ctx, now - start);
  if (!pulse || useView(ctx, pulse) || (reported && now - mapPressAt < 350))
    return;
  bool sent = controlId(idsCtx[MAPINPUT], 1.f);
  if (start != previousRequest || pulse != lastPulse) {
    diag(
            "JF map retry=%u elapsed=%ld active=%d invoke=%d context=%x\n",
            pulse, now - start, !!(ctx & BIT(MAPINPUT)), sent, ctx);
    previousRequest = start;
    lastPulse = pulse;
  }
}
// RICO's Weapons/Items tab also identifies the in-car wheel where
// slot navigation is inactive. Leave pointer tracking to the stock host.
static void pollOnce(unsigned buttons, int wheel) {
  static long last;
  static unsigned old;
  long now = milliseconds();
  if ((buttons & ~buttonMask(OPENMAP)) || (wheel && !binds[OPENMAP][wheel>0?129:130]) || phone || menu)
    requested = 0;
  if (now - last < 16)
    return;
  last = now;
  bool focused = api.input.window_focused && api.input.window_focused();
  unsigned ctx = focused && !menu ? contexts() : 0;
  if (!menu)
    phoneContext = phoneMenu(ctx);
  if (phone)
    ctx = 0;
  if (!focused || menu || phone)
    footStart = settingsStart = 0;
  pinCandidate = ctx==(BIT(MAPINPUT)|BIT(MINI_ACTION)|BIT(MINI_QUIT));
  workoutScreen = (ctx & BIT(MINI_QUIT)) && !(ctx & (BIT(PLAY) | BIT(VEHACCEL) | BIT(MAPMOVE) | BIT(GAMEOK) | BIT(HOTX)));
  carMenu = !!(ctx & (BIT(VEHACCEL) | BIT(RADIOAXIS)));
  if ((ctx ^ mapContext) & (BIT(PLAY)|BIT(MAPMOVE)|BIT(MAPOK)|BIT(MAPINPUT)|BIT(BIKEBRAKE)))
    diag("map context=%x gameplay=%d map=%d\n", ctx, mapGameplay(ctx), onMap());
  mapContext = ctx;
  playing = mapGameplay(ctx);
  bool wasHot = hot;
  hot = (ctx & BIT(HOTX)) && (ctx & BIT(HOTY)) && !(ctx & BIT(MAPMOVE));
  unsigned mask = 0;
  if (hot) {
    for (int k = 1; k < 256; k++)
      if (moving[k])
        for (int i = 0; i < 4; i++)
          if (binds[dirs[i]][k])
            mask |= 1u << i;
  } else if (old || !focused || wasHot)
    for (int k = 1; k < 256; k++)
      moving[k] = false;
  ringMask = mask;
  if (old != mask) {
    float x, y;
    ringAxes(mask, &x, &y);
    pairedEvent(0x3010, 3, x);
    pairedEvent(0x3011, 3, y);
    old = mask;
  }
  mapViewPoll(ctx, now, pairedEvent);
  long start = requested;
  if (!start)
    return;
  bool opened = onMap() || (ctx & (BIT(MAPMOVE) | BIT(MAPOK)));
  if (opened || !focused || !playing || now - start >= 2000) {
    if (atomic_compare_exchange_strong(&requested, &start, 0))
      diag("JF map %s elapsed=%ld context=%x\n",
              opened     ? "opened"
              : !playing ? "left gameplay"
                         : "expired",
              now - start, ctx);
  }
}
#undef GET
#undef BIT

static void contextPoll(unsigned buttons, int wheel) {
  static atomic_flag polling = ATOMIC_FLAG_INIT;
  if (atomic_flag_test_and_set(&polling))
    return;
  pollOnce(buttons, wheel);
  atomic_flag_clear(&polling);
}
