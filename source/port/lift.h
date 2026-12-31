// JF native_gym supplies the force curve. Use PengVIn's built-in PAD natives
// so no physical controller, companion DLL or extra mod is required.
extern float lift_force(bool grip, int dy, int reach);
static atomic_uint gymDepth;
static atomic_int gymMode, travel = 120, liftY, liftMeter;
static atomic_bool pinCandidate;
static atomic_bool gymActive, grip, push, effort, readError;
static double linger, scanIn;
static bool hadGrip, hadPush;
static atomic_bool cardio, workoutScreen, movingIcon, weightMode;
static atomic_int cardioX, cardioY;
static atomic_uint cardioCap;
static _Atomic float dialX, dialY, dialLevel;
static double phase;
#include "meter.h"
static void cardioMove(int dx, int dy) {
  if (cardio && !grip && !push) {
    atomic_fetch_add(&cardioX, dx);
    atomic_fetch_add(&cardioY, dy);
  }
}
// Relative mouse input stays confined to the dial. Twelve o'clock is
// zero, with increasing effort clockwise. Returning to centre releases.
static bool cardioTap(bool enabled, double dt) {
  int dx = atomic_exchange(&cardioX, 0), dy = atomic_exchange(&cardioY, 0);
  if (!enabled) {
    phase = dialX = dialY = dialLevel = 0;
    return false;
  }
  float x = dialX + dx / 110.f, y = dialY + dy / 110.f;
  float radius = hypotf(x, y);
  dialX = x / fmaxf(1, radius);
  dialY = y / fmaxf(1, radius);
  if (radius < .085f) {
    phase = dialLevel = 0;
    return false;
  }
  // atan2f links to GLIBC_2.43 on newer hosts. Keep the older double ABI.
  float angle = atan2((double)x, -(double)y) / (2 * M_PI);
  float level = angle < 0 ? angle + 1 : angle;
  dialLevel = level;
  if (level < .015f) {
    phase = 0;
    return false;
  }
  // The title only accepts pushes. Let it coast down when above target.
  long sample = meterAt;
  float error = level - meterSteps / 64.f;
  bool fresh = sample && milliseconds() - sample < 250;
  if (phase > 0) {
    phase -= dt;
    if (phase > 0)
      return true;
    phase = fresh && error < .12f ? -.13 : -.045;
    return false;
  }
  if (fresh) {
    phase = fmin(0, phase + dt);
    if (error < .025f || phase < 0)
      return false;
  } else {
    phase += dt * level;
    if (phase < 0)
      return false;
  }
  phase = .045;
  return true;
}

// Same live prompt table used by RICO's drawn_prompts().
static unsigned effortCap(void) {
  uintptr_t h, entries;
  uint32_t size, n;
#define FETCH(a, v) read_title((a), (uint8_t *)&(v), sizeof(v))
  if (!api.memory.read || api.title_image_size < 0x7bc5de0 ||
      !FETCH(api.title_base + 0x7bc5dd8, h) || !h || !FETCH(h, entries) ||
      !entries || !FETCH(h + 8, size) || size != 0x58 || !FETCH(h + 12, n) ||
      n > 64)
    return 0;
  for (unsigned i = 0; i < n; i++) {
    uint32_t row[22];
    if (FETCH(entries + i * size, row) && row[19] == 1 &&
        row[4] != UINT32_MAX && row[2] == 0x37933367 && row[0] >= 100 &&
        row[0] < 200)
      return row[0];
  }
#undef FETCH
  return 0;
}

static uint32_t action_id(const char *s) {
  uint32_t h = 0;
  while (*s) {
    h += tolower((unsigned char)*s++);
    h += h << 10;
    h ^= h >> 6;
  }
  h += h << 3;
  h ^= h >> 11;
  return h + (h << 15);
}
// Prompt layout and known gym labels from PengVIn RICO's typing.rs.
static bool gymActions(void) {
  static const char *ids[] = {
      "INPUT_SCRIPT_LT", "INPUT_SCRIPT_RT", "INPUT_MINIGAME_QUIT",
      "INPUT_SCRIPT_LB", "INPUT_SCRIPT_RB", "INPUT_SCRIPT_RIGHT_AXIS_X"};
  static uintptr_t cached, at[6];
  static uint32_t count;
  uintptr_t a;
  uint32_t n;
  if (!api.title_base || !api.memory.read || api.title_image_size < 0xab77be0 ||
      !read_title(api.title_base + 0xab77bd8, (uint8_t *)&a, 8) || !a ||
      !read_title(api.title_base + 0xab77bd4, (uint8_t *)&n, 4) || !n ||
      n > 0x4000)
    return false;
  if (cached != a || count != n) {
    memset(at, 0, sizeof at);
    uint32_t ids32[6];
    for (int j = 0; j < 6; j++)
      ids32[j] = action_id(ids[j]);
    for (unsigned i = 0; i < n; i++) {
      uint32_t id;
      uintptr_t ptr = a + 0x160 * i;
      if (!read_title(ptr + 0x128, (uint8_t *)&id, 4))
        return false;
      for (int j = 0; j < 6; j++)
        if (id == ids32[j])
          at[j] = ptr;
    }
    cached = a;
    count = n;
  }
  uint32_t quit;
  if (cardioCap && at[2] && read_title(at[2] + 0x158, (uint8_t *)&quit, 4) &&
      (quit & 2))
    return true;
  for (int j = 0; j < 6; j++) {
    uint32_t flags;
    if (!at[j]) {
      if (j < 3)
        return false;
      continue;
    }
    if (!read_title(at[j] + 0x158, (uint8_t *)&flags, 4) ||
        !!(flags & 2) != (j < 3))
      return false;
  }
  return true;
}
static bool equipment(void) {
  if (!api.memory.read || !api.title_base || api.title_image_size < 0x9e25808)
    return false;
  uintptr_t m = 0, a = 0, p = 0;
  uint16_t n = 0;
#define READ(at, v) read_title((at), (uint8_t *)&(v), sizeof(v))
  if (!READ(api.title_base + 0x9e25800, m) || !m || !READ(m + 0x118, a) || !a ||
      !READ(m + 0x120, n) || n > 64)
    return false;
  for (int i = 0; i < n; i++) {
    uint32_t id;
    if (!READ(a + 8 * i, p) || !p || !READ(p + 0xb60, id))
      continue;
    switch (id) {
    case 0x9d78f1a8:
    case 0x6335312a:
    case 0x8d6b6e6e:
    case 0x8b548ac6:
    case 0x82d7ad42:
    case 0x0031645f:
    case 0xd21a514c:
      return true;
    }
  }
#undef READ
  return false;
}
static bool controlId(uint32_t id, float value) {
  uint32_t bits;
  memcpy(&bits, &value, 4);
  uint64_t args[] = {0, id, bits}, result[4] = {};
  return api.natives.invoke &&
         api.natives.invoke(0x045C4FA1175DA798ULL, args, 3, result, 4);
}
static bool control(const char *name, float value) {
  return controlId(action_id(name), value);
}
static void dropGrip(void) {
  cardio = false;
  if (!probingDial) meterAt = 0;
  cardioTap(false, 0);
  grip = push = effort = false;
  gymDepth = 0;
  liftMeter = liftY = 0;
  lift_force(false, 0, 120);
}
static void liftTick(double dt) {
  if (hostGym && gymMode == 0) weightMode=true;
  if ((scanIn -= dt) <= 0) {
    scanIn = .1;
    bool weights = gymMode == 0 && equipment();
    if (!workoutScreen && !hostGym) weightMode=false;
    if (weights || hostGym) weightMode=true;
    if (weightMode) dialSeen=0;
    unsigned cap = gymMode == 0 && treadmillEnabled ? effortCap() : 0;
    static long lastCardio;
    long now = milliseconds();
    if (cap) lastCardio = now;
    if (!cap && lastCardio && now - lastCardio < 350) cap = cardioCap;
    cardioCap = cap;
    // Cycling can expose Quit without both SCRIPT triggers. Probe the dial
    // without consuming mouse input until a live effort ring is visible.
    probingDial = gymMode == 0 && treadmillEnabled && !phone && !menu &&
                  workoutScreen && !weights;
    bool workout = gymMode == 0 && (hostGym || gymActions() ||
                   (workoutScreen && (cap || (probingDial && recentDial()))));
    bool active = gymMode == 0 && treadmillEnabled && !phone && !menu &&
                  (!weights && (workout || (workoutScreen && cardio && meterVisible())));
    if (cardio != active)
      diag("Native Input cardio active=%d cap=%u\n", active, cap);
    cardio = active;
    if (!active && !probingDial) meterAt = 0;
    meterStart();
    if (workout || weights || meterVisible())
      linger = .65;
  }
  linger = fmax(0, linger - dt);
  gymActive = !phone && !menu &&
              (gymMode == 1 || (gymMode == 0 && (hostGym || linger > 0)));
  if (!gymActive) dropGrip();
  static bool dialWasVisible;
  bool visible = meterVisible() && gymActive;
  if (visible != dialWasVisible) {
    diag("gym dial=%d steps=%d cap=%u probe=%d\n",visible,meterSteps,cardioCap,probingDial);
    dialWasVisible = visible;
  }
  bool heldNow = gymActive && weightMode && grip;
  bool tap = atomic_exchange(&effort, false);
  bool press = gymActive && (push || tap);
  bool movingTap = cardioTap(visible && !heldNow && !press, dt);
  press |= movingTap;
  bool ok = true;
  if (heldNow || hadGrip) {
    float f = lift_force(heldNow, atomic_exchange(&liftY, 0), travel);
    gymDepth = (unsigned)lroundf(f * 65535);
    extern float lift_position(void);
    float target = heldNow ? 1000 * lift_position() / travel : 0;
    liftMeter =
        heldNow
            ? lroundf(liftMeter + (target - liftMeter) * (1 - expf(-dt * 18)))
            : 0;
    ok &= control("INPUT_SCRIPT_LT", f);
    ok &= control("INPUT_SCRIPT_RT", f);
    ok &= control("INPUT_CONTEXT_LT", f);
    ok &= control("INPUT_CONTEXT_RT", f);
  }
  if (press || hadPush)
    ok &= control("INPUT_SCRIPT_RDOWN", press ? 1 : 0);
  if (heldNow || press)
    readError = !ok;
  hadGrip = heldNow;
  hadPush = press;
}
static void liftMouse(unsigned b, unsigned edge, int dy) {
  if (b & 2) {
    if (grip)
      liftY += dy;
    else
      liftY = 0;
    grip = true;
  } else
    grip = false;
  if (edge & 1)
    effort = true;
  push = b & 1;
}
