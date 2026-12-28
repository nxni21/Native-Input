#include "input.c"
#include <assert.h>
static int hover(int fps, int x, int y, float expected) {
  cardioTap(false, 0);
  cardioMove(x, y);
  int taps = 0;
  bool prev = false;
  for (int i = 0; i < fps * 3; i++) {
    bool now = cardioTap(true, 1.0 / fps);
    assert(fabsf(dialLevel - expected) < .001);
    taps += now && !prev;
    prev = now;
  }
  return taps;
}
int main(void) {
  cardio = true;
  const char icon[] = "rico:input_icons::Main_Button_1127";
  assert(!gymPicture(icon, strlen(icon)));
  for (int fps = 30; fps <= 120; fps *= 2) {
    assert(!hover(fps, 0, -110, 0));
    int low = hover(fps, 110, 0, .25);
    int mid = hover(fps, 0, 110, .5);
    int high = hover(fps, -110, 0, .75);
    assert(low > 0 && mid > low && high > mid);
    cardioMove(110, 0);
    assert(!cardioTap(true, .016) && dialLevel == 0);
  }
  uint8_t ring[256];
  for (int i = 0; i < 64; i++) {
    ring[4 * i] = i < 32 ? 249 : 103;
    ring[4 * i + 1] = i < 32 ? 138 : 84;
    ring[4 * i + 2] = i < 32 ? 177 : 92;
    ring[4 * i + 3] = 255;
  }
  meterSample(ring);
  assert(meterVisible() && meterSteps == 32 && gymPicture(icon, strlen(icon)));
  tab=3; py=394; px=100;
  settingsClick();
  assert(!treadmillEnabled && !meterVisible() && gymMode == 0);
  px=400;
  settingsClick();
  assert(treadmillEnabled && !meterVisible());
  meterSample(ring);
  assert(meterVisible());
  memset(ring, 0, sizeof ring);
  meterSample(ring);
  assert(!meterVisible() && !gymPicture(icon, strlen(icon)));
  meterAt = milliseconds();
  meterSteps = 32;
  assert(!hover(60, 110, 0, .25));
  assert(!hover(60, 0, 110, .5));
  assert(hover(60, -110, 0, .75) > 0);
  cardio = false;
  assert(!gymPicture(icon, strlen(icon)));
  char line[512];
  assert(encodeHorn(line, "INPUT_VEH_HORN = E", "INPUT_VEH_CAR_BOOST = Shift"));
  assert(!strcmp(
      line, "INPUT_VEH_HORN = E unless RICO_NITROUS, Shift if RICO_NITROUS"));
  decodeHorn(line);
  assert(!strcmp(line, "INPUT_VEH_HORN = E"));
  assert(
      encodeHorn(line, "INPUT_VEH_HORN = G, H", "INPUT_VEH_CAR_BOOST = J, K"));
  assert(strstr(line, "J if RICO_NITROUS, K if RICO_NITROUS"));
  decodeHorn(line);
  assert(!strcmp(line, "INPUT_VEH_HORN = G, H"));
  loadprofile();
  assert(safe);
  assert(commit(rows));
  assert(commit(rows));
}
