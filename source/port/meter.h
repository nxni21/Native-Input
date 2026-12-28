// Sample the game's own fill at the middle of its 10px band. The outer
// target band and mod overlay are not part of this measurement.
static atomic_bool treadmillEnabled = true;
static atomic_long meterAt;
static bool meterVisible(void) {
  long seen = meterAt;
  return treadmillEnabled && cardio && seen && milliseconds() - seen < 250;
}
static atomic_int meterSteps;
static atomic_bool meterStop;
static pthread_t meterThread;
static bool meterStarted;
static int meterRead(const uint8_t *rgba) {
  int track = 0, filled = 0, misses = 0;
  for (int i = 0; i < 64; i++) {
    const uint8_t *p = rgba + 4 * i;
    int r = p[0], g = p[1], b = p[2];
    bool lit = r > 185 && ((g > 180 && b > 180) || (r - g > 40 && b > 100));
    if (p[3] && (lit || (r > 65 && r < 160 && g > 45 && g < 140 && b > 55 &&
                         b < 150 && r >= g)))
      track++;
    if (lit && p[3]) {
      if (misses > 3)
        return -1;
      filled = i + 1;
    } else
      misses++;
  }
  return track >= 55 ? filled : -1;
}
static void meterSample(const uint8_t *rgba) {
  int steps = meterRead(rgba);
  if (steps < 0) {
    meterAt = 0;
    return;
  }
  meterSteps = steps;
  meterAt = milliseconds();
}
static void *meterWorker(void *unused) {
  while (!meterStop) {
    if (!cardio || !gymActive || !treadmillEnabled) {
      meterAt = 0;
      usleep(50000);
      continue;
    }
    uint32_t w, h;
    uintptr_t ctx = api.window.ctx;
    if (!api.window.sample_shown(ctx, NULL, 0, NULL, &w, &h) || !w || !h) {
      usleep(80000);
      continue;
    }
    pengvin_window_point_t points[64];
    uint8_t rgba[256];
    float q = fminf(w / 1920.f, h / 1080.f);
    for (int i = 0; i < 64; i++) {
      float a = (i + .5f) * 2 * M_PI / 64;
      points[i].x = lroundf(.5f * w + q * (204 + 38 * sinf(a)));
      points[i].y = lroundf(.5f * h + q * (44 - 38 * cosf(a)));
    }
    if (api.window.sample_shown(ctx, points, 64, rgba, NULL, NULL) && cardio) {
      meterSample(rgba);
    }
    usleep(30000);
  }
  return NULL;
}
static void meterStart(void) {
  if (!meterStarted && api.window.sample_shown && cardio) {
    meterStop = false;
    meterStarted = pthread_create(&meterThread, NULL, meterWorker, NULL) == 0;
  }
}
static void meterEnd(void) {
  meterStop = true;
  if (meterStarted)
    pthread_join(meterThread, NULL);
  meterStarted = false;
}
