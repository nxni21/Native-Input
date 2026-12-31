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
static float iconX, iconY;
static uint32_t makeIcon(uintptr_t u,uint32_t w,uint32_t h) { assert(w==96 && h==96); return 1; }
static int updateIcon(uintptr_t u,uint32_t id,const uint8_t *pixels,size_t n,uint32_t stride) {
  assert(pixels[3]==0 && pixels[(70*96+48)*4+3]==255);
  return 1;
}
static void freeIcon(uintptr_t u,uint32_t id) {}
static int showIcon(uintptr_t u,uint32_t id,float x,float y,float w,float h,float r,float g,float b,float a) {
  iconX=x; iconY=y; return 1;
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
  workoutScreen = true;
  pinCandidate=true;
  assert(!gymPicture(icon,strlen(icon)) && !meterVisible());
  pinCandidate=false;
  assert(gymPicture(icon, strlen(icon)) && meterVisible());
  uint8_t ring[256];
  for (int i = 0; i < 64; i++) {
    ring[4 * i] = i < 32 ? 249 : 103;
    ring[4 * i + 1] = i < 32 ? 138 : 84;
    ring[4 * i + 2] = i < 32 ? 177 : 92;
    ring[4 * i + 3] = 255;
  }
  meterSample(ring);
  assert(meterVisible() && meterSteps == 32 && gymPicture(icon, strlen(icon)));
  // Replay the bright right side and dark left side at 3 o'clock.
  for (int i=0;i<64;i++) {
    const uint8_t fill[]={249,248,251,255}, bright[]={170,153,160,255}, dark[]={121,104,111,255};
    memcpy(ring+4*i,i<16 ? fill : i<33 ? bright : dark,4);
  }
  assert(meterRead(ring)==16);
  meterSample(ring);
  assert(hover(60,110,0,.25)==0);
  assert(hover(60,0,110,.5)>0);
  tab=3; py=394; px=100;
  settingsClick();
  assert(!treadmillEnabled && !meterVisible() && gymMode == 0);
  px=400;
  settingsClick();
  assert(treadmillEnabled && !meterVisible());
  assert(gymPicture(icon,strlen(icon)));
  meterSample(ring);
  assert(meterVisible());
  memset(ring, 0, sizeof ring);
  meterSample(ring);
  assert(meterVisible());
  meterAt -= 260;
  assert(meterVisible());
  dialSeen -= 120;
  assert(!meterVisible());
  meterAt = milliseconds();
  meterSteps = 32;
  assert(!hover(60, 110, 0, .25));
  assert(!hover(60, 0, 110, .5));
  assert(hover(60, -110, 0, .75) > 0);
  workoutScreen = cardio = false;
  assert(!gymPicture(icon, strlen(icon)));
  workoutScreen = true;
  assert(gymPicture(icon, strlen(icon)));
  scanIn = 0;
  meterAt = milliseconds();
  liftTick(.016);
  assert(gymActive && cardio && meterVisible());
  binds[GRIP][125] = true;
  mouse(0,2,0,-30,0);
  assert(!grip);
  mouse(0,0,0,0,0);
  workoutScreen = true;
  Surface hud={.width=1920,.height=1080,.canvas_create=makeIcon,.canvas_update=updateIcon,
    .canvas_destroy=freeIcon,.canvas_draw=showIcon};
  cardioTap(false,0);
  assert(drawDial(&hud));
  float x=iconX, y=iconY;
  cardioMove(110,0);
  cardioTap(true,.016);
  assert(drawDial(&hud) && iconX==x+18 && iconY==y);
  gymMode = 2;
  liftTick(.016);
  assert(!gymActive && !meterVisible());
  workoutScreen = false;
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
