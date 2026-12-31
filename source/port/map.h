// JF mouselook.rs map handler, adapted to PengVIn's Win64 entry bridge.
// Only use the camera during its own update. Never keep a widget across frames.
#include <math.h>
#include <stdatomic.h>
#include <time.h>
static atomic_long mapSeen;
static atomic_int panSpeed = 7;
static atomic_bool cursorMode = true, followCursor, hostGym, hostMap, legend;
static _Thread_local _Alignas(16) float pos[4];
// JF map_center_cursor_before. Only override the game's recenter call.
static atomic_bool centerPending, freePointer;
static atomic_uint pointerTarget; // normalized x,y packed together, zero
                                  // relinquishes mouse control
static void mapPointerOwner(bool want) {
  want = want && api.input.set_cursor_visible && api.input_more.pointer_view;
  if (atomic_exchange(&freePointer, want) == want)
    return;
  pointerTarget = 0;
  followCursor = false;

  api.input.set_cursor_visible(api.input.ctx, want);
  fprintf(stderr, "JF map free pointer=%d\n", want);
}

static void centerMap(uintptr_t user, pengvin_regs_t *regs) {
  if (cursorMode && followCursor && !legend && !centerPending && pos[0] > 0)
    regs->rdx = (uintptr_t)pos;
}
static atomic_int mapDX, mapDY, panX, panY, zoomSteps, screenW = 1920,
                                                       screenH = 1080;
// Input and camera callbacks can run on different threads. Only the camera
// thread updates pos and calls the game's cursor setter.
static void requestMapCenter(void) {
  followCursor = false;
  pointerTarget = 0;
  centerPending = true;
}
static bool consumeMapCenter(void) {
  if (!atomic_exchange(&centerPending, false))
    return false;
  pos[0] = pos[1] = .5f;
  followCursor = false;
  mapDX = mapDY = panX = panY = zoomSteps = 0;
  return true;
}
static void moveMapCursor(int x, int y) {
  pos[0] = fminf(.997f, fmaxf(.003f, pos[0] + (float)x / fmaxf(1, screenW)));
  pos[1] = fminf(.997f, fmaxf(.003f, pos[1] + (float)y / fmaxf(1, screenH)));
}
// A visible mod pointer releases PengVIn's camera capture. Do not mix
// relative counts (including pointer warps) with these picture coordinates.
static void sampleFreePointer(int *dx, int *dy, bool click) {
  static unsigned last;
  if (!freePointer) {
    last = 0;
    return;
  }
  *dx = *dy = 0;
  pengvin_pointer_view_t v = {.size = sizeof v};
  if (!api.input_more.pointer_view(api.input_more.ctx, &v) ||
      !(v.flags & PENGVIN_POINTER_IN_WINDOW) || !isfinite(v.x) ||
      !isfinite(v.y) || !(v.picture[2] > v.picture[0]) ||
      !(v.picture[3] > v.picture[1])) {
    last = 0;
    return;
  }
  float u = (v.x - v.picture[0]) / (v.picture[2] - v.picture[0]);
  float w = (v.y - v.picture[1]) / (v.picture[3] - v.picture[1]);
  unsigned x = lroundf(fminf(.997f, fmaxf(.003f, u)) * 65535);
  unsigned y = lroundf(fminf(.997f, fmaxf(.003f, w)) * 65535);
  unsigned here = (x << 16) | y, prev = last;
  last = here;
  if (legend || centerPending || (!click && here == prev))
    return;
  if (prev) {
    *dx = lroundf(((int)x - (int)(prev >> 16)) * screenW / 65535.f);
    *dy = lroundf(((int)y - (int)(prev & 65535)) * screenH / 65535.f);
  }
  pointerTarget = here;
}
// The camera job can migrate between workers. Keep a shared target until
// keyboard navigation or a mode change releases it. pos is scratch space
// for this worker's Win64 calls, never the source of a stationary hover.
static bool advancePointer(int x, int y) {
  unsigned target = atomic_load(&pointerTarget);
  if (freePointer) {
    if (!target)
      return false;
    pos[0] = (target >> 16) / 65535.f;
    pos[1] = (target & 65535) / 65535.f;
    return true;
  }
  if (!x && !y)
    return false;
  moveMapCursor(x, y);
  return true;
}
static long milliseconds(void) {
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return t.tv_sec * 1000 + t.tv_nsec / 1000000;
}
static bool onMap(void) {
  long last = mapSeen;
  return last && milliseconds() - last < 180;
}
static void mapMotion(int dx, int dy, bool drag, int wheel) {
  mapDX += dx;
  mapDY += dy;
  if (drag) {
    panX += dx;
    panY += dy;
  }
  if (wheel)
    zoomSteps += wheel > 0 ? 1 : -1;
}
#define READMAP(a, v) read_title((a), (uint8_t *)&(v), sizeof(v))
#define GAME(off, ret, ...)                                                    \
  ((ret(__attribute__((ms_abi)) *)(__VA_ARGS__))(base + (off)))
// Project both endpoints onto the same map plane (JF drag_world_delta).
// At the edges use a centered segment to keep the casts within the viewport.
typedef uint8_t(__attribute__((ms_abi)) * MapCast)(uintptr_t, const float *,
                                                   float, float *);
static bool projectDrag(MapCast cast, uintptr_t view, float plane, int dx,
                        int dy, float *out) {
  if (!cast || !isfinite(plane))
    return false;
  float u = dx / fmaxf(1, screenW), v = dy / fmaxf(1, screenH);
  _Alignas(16) float from[4] = {pos[0] - u, pos[1] - v},
                     to[4] = {pos[0], pos[1]}, a[4] = {NAN, NAN},
                     b[4] = {NAN, NAN};
  if (fminf(from[0], to[0]) < .02f || fmaxf(from[0], to[0]) > .98f ||
      fminf(from[1], to[1]) < .12f || fmaxf(from[1], to[1]) > .98f) {
    u = fminf(.8f, fmaxf(-.8f, u));
    v = fminf(.7f, fmaxf(-.7f, v));
    from[0] = .5f - u * .5f;
    from[1] = .5f - v * .5f;
    to[0] = .5f + u * .5f;
    to[1] = .5f + v * .5f;
  }
  if (!cast(view, from, plane, a) || !cast(view, to, plane, b))
    return false;
  out[0] = a[0] - b[0];
  out[1] = a[1] - b[1];
  float length = hypotf(out[0], out[1]);
  return length > 0 && length <= 8000;
}
static void pixelDrag(float heading, float zoom, int dx, int dy, float *out) {
  float a = isfinite(heading) ? heading * .017453293f : 0;
  float k = 2.5f / (isfinite(zoom) && zoom > .05f ? zoom : 1.f);
  out[0] = (-dx * cosf(a) + dy * sinf(a)) * k;
  out[1] = (dy * cosf(a) + dx * sinf(a)) * k;
}
static void scaleDrag(float *delta, int speed) {
  delta[0] *= speed * .1f;
  delta[1] *= speed * .1f;
}
static void cancelPanLerp(uintptr_t c) {
  uint32_t active, zero = 0;
  if (api.memory.write && READMAP(c + 0x350, active) && active) {
    api.memory.write(c + 0x350, (uint8_t *)&zero, 4);
    api.memory.write(c + 0x478, (uint8_t *)&zero, 4);
  }
}
// JF interior zoom-out. Fail closed if this build cannot report its lock.
static bool exitInterior(uintptr_t base, int wheel) {
  uintptr_t mgr;
  uint8_t locked, bytes[8];
  static const uint8_t sig[]={0x56,0x57,0x53,0x48,0x83,0xec,0x20,0x48};
  return wheel<0 && api.title_image_size>=0x74fc268 &&
      READMAP(base+0x74fc260,mgr) && mgr && mgr<=UINTPTR_MAX-0x486 &&
      READMAP(mgr+0x486,locked) && !locked &&
      READMAP(base+0x22da980,bytes) && !memcmp(bytes,sig,sizeof sig);
}
static void mapUpdate(uintptr_t user, pengvin_regs_t *regs) {
  uintptr_t h = regs->rsi, base = api.title_base, vt, bound, c = regs->rax,
            view;
  uint8_t enabled, v1, v2, active, inside;
  uint32_t flags, opening;
  if (!h || !READMAP(h, vt) || vt != base + 0x61bae50 ||
      !READMAP(h + 0x3c, enabled) || !enabled || !READMAP(h + 0x48, bound) ||
      !bound || !c || (c & 15) || !READMAP(c + 0x148, flags) ||
      (flags & 0x400) || !READMAP(c + 0x153, v1) || v1 != 1 ||
      !READMAP(c + 0x155, v2) || v2 != 1 || !READMAP(c + 0x1c0, view) ||
      !view || !READMAP(c + 0x450, opening) || opening ||
      !READMAP(h + 0x159, active))
    return;

  if (!onMap()) {
    fprintf(stderr, "JF map camera active, cursor mode=%d\n", (int)cursorMode);
    if (!hostMap)
      legend = false;
    pos[0] = pos[1] = .5f;
    followCursor = false;
    mapDX = mapDY = panX = panY = zoomSteps = 0;
  }
  mapSeen = milliseconds();
  if (consumeMapCenter()) {
    if (cursorMode)
      GAME(0x23246d0, void, uintptr_t, float *)(h, pos);
    return;
  }
  int x = atomic_exchange(&mapDX, 0), y = atomic_exchange(&mapDY, 0),
      dx = atomic_exchange(&panX, 0), dy = atomic_exchange(&panY, 0),
      wheel = atomic_exchange(&zoomSteps, 0);
  if (!cursorMode || legend) {
    return;
  }
  if (advancePointer(x, y) || wheel)
    followCursor = true;
  if (!followCursor)
    return;
  if (!active) {
    GAME(0x2324060, void, uintptr_t)(h);
    GAME(0x23240c0, void, uintptr_t, uint8_t)(h, 1);
  }
  // JF map_cam_returned: suspend blip attraction during mouse pointing.
  // Leave native selection alone while navigating with keys.
  uint8_t mode = 2;
  static atomic_bool warned;
  if ((!api.memory.write || !api.memory.write(c + 0x48b, &mode, 1)) &&
      !atomic_exchange(&warned, true))
    fprintf(stderr, "JF map: unable to disable marker attraction\n");
  GAME(0x23246d0, void, uintptr_t, float *)(h, pos);
  GAME(0x23240c0, void, uintptr_t, uint8_t)(h, 1);
  int speed = panSpeed;
  bool dragging = (dx || dy) && speed > 0;
  if (dragging || wheel)
    cancelPanLerp(c);
  if (dragging) {
    float plane;
    _Alignas(16) float delta[4] = {0};
    if (!READMAP(c + 0x308, plane) ||
        !projectDrag((MapCast)(base + 0x22da8c0), view, plane, dx, dy, delta)) {
      float heading = 0, z = 1;
      READMAP(c + 0x238, heading);
      READMAP(c + 0x314, z);
      pixelDrag(heading, z, dx, dy, delta);
    }
    scaleDrag(delta, speed);
    GAME(0x22daac0, uint8_t, uintptr_t, float *)(c, delta);
  }
  if (wheel && !READMAP(c + 0x3cc, inside)) wheel=0;
  if (wheel && inside) {
    if (exitInterior(base,wheel)) {
      GAME(0x22da980, void, uintptr_t, uint8_t, uint8_t)(c,0,1);
      GAME(0x23240c0, void, uintptr_t, uint8_t)(h,1);
    } else wheel=0;
  } else if (wheel)
    GAME(0x22daf20, uint8_t, uintptr_t, float,
         float *)(c, powf(1.24f, fminf(12, fmaxf(-12, wheel))), pos);
  if (dragging || wheel) {
    GAME(0x22c9be0, void, uintptr_t)(c);
    GAME(0x2324120, void, uintptr_t, uint8_t)(h, 1);
  }
}
static bool install_map(void) {
  if (!api.title_base || api.title_image_size < 0x61bae58 || !api.memory.read ||
      !api.detours.install || !api.detours.remove)
    return false;
  static const struct {
    int off, n;
    uint8_t sig[12];
  } checks[] = {
      {0x2322ea0, 8, {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54}},
      {0x2324060, 8, {0x56, 0x57, 0x48, 0x83, 0xec, 0x48, 0x48, 0x89}},
      {0x23246d0, 8, {0x56, 0x57, 0x53, 0x48, 0x83, 0xec, 0x50, 0xc5}},
      {0x23240c0, 8, {0x48, 0x81, 0xc1, 0x59, 1, 0, 0, 0x45}},
      {0x22da8c0, 8, {0x56, 0x48, 0x83, 0xec, 0x30, 0x48, 0x89, 0xce}},
      {0x22daac0, 5, {0x56, 0x48, 0x83, 0xec, 0x60}},
      {0x22daf20,
       12,
       {0x48, 0x83, 0xec, 0x28, 0x48, 0x83, 0xb9, 0xc0, 1, 0, 0, 0}},
      {0x22c9be0, 8, {0x56, 0x48, 0x83, 0xec, 0x40, 0xc4, 0xe2, 0x79}},
      {0x2324120, 8, {0x38, 0x91, 0x5b, 1, 0, 0, 0x75, 1}}};
  for (unsigned i = 0; i < sizeof checks / sizeof *checks; i++) {
    uint8_t bytes[12];
    if (!read_title(api.title_base + checks[i].off, bytes, checks[i].n) ||
        memcmp(bytes, checks[i].sig, checks[i].n))
      return false;
  }
  uint8_t call[5];
  int32_t rel;
  if (!read_title(api.title_base + 0x2323392, call, 5) || call[0] != 0xe8)
    return false;
  memcpy(&rel, call + 1, 4);
  if (0x2323397 + rel != 0x23246d0)
    return false;
  // mov rsi,rcx / mov rcx,[rcx+30h] / call getCamera. RSI retains
  // the handler and RAX holds the live camera in the after callback.
  static const uint8_t lookup[] = {0x48, 0x89, 0xce, 0x48, 0x8b, 0x49,
                                   0x30, 0xe8, 0x58, 0x11, 0,    0};
  uint8_t bytes[sizeof lookup];
  if (!api.hooks.stage_call ||
      !read_title(api.title_base + 0x2322ebc, bytes, sizeof bytes) ||
      memcmp(bytes, lookup, sizeof bytes) ||
      !api.hooks.stage_call(api.hooks.ctx, api.title_base + 0x2322ec3,
                            api.title_base + 0x2324020, NULL, mapUpdate, 0,
                            NULL, false))
    return false;
  // The setter prologue is unsupported by the runtime detour relocator.
  // Intercept only the verified direct call that recenters the reticle.
  bool linked = api.hooks.stage_call &&
                api.hooks.stage_call(api.hooks.ctx, api.title_base + 0x2323392,
                                     api.title_base + 0x23246d0, centerMap,
                                     NULL, 0, NULL, false);
  fprintf(stderr, "JF map cursor call hook staged=%d\n", linked);
  return true;
}
#undef GAME
#undef READMAP
