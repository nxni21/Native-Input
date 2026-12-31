#include "input.c"
#include <assert.h>
static int labels, keyRects;
static float topX, topY, fillY, fillHeight;
static void draw(uintptr_t u, float x, float y, pengvin_utf8_t s, float f,
                 float r, float g, float b, float a, int32_t align) {
  if (hot) {
    assert(x >= 1160 && x < 1250 && y > 685 && y < 760);
    if (s.len == 1 && s.data[0] == 'W') {
      topX = x;
      topY = y;
    }
  }
  labels++;
}
static void rect(uintptr_t u, float x, float y, float w, float h, float r,
                 float g, float b, float a, float radius) {
  if (w==12) { fillY=y; fillHeight=h; }
  if (hot) {
    assert(w == 17 && h == 17);
    keyRects++;
  }
}
static float force[5];
static int sent;
static bool invoke(uint64_t h, const uint64_t *a, size_t n, uint64_t *r,
                   size_t nr) {
  assert(h == 0x045C4FA1175DA798ULL && n == 3 && a[0] == 0);
  const char *ids[] = {"INPUT_SCRIPT_LT", "INPUT_SCRIPT_RT", "INPUT_CONTEXT_LT",
                       "INPUT_CONTEXT_RT", "INPUT_SCRIPT_RDOWN"};
  for (int i = 0; i < 5; i++)
    if (a[1] == action_id(ids[i])) {
      memcpy(&force[i], a + 2, 4);
      sent++;
      r[0] = 1;
      return true;
    }
  return false;
}
static bool prompts(uintptr_t at, uint8_t *out, size_t n) {
  uintptr_t v = 0;
  switch (at) {
  case 0x9e26800:
    v = 0x10000;
    break;
  case 0x10118:
    v = 0x20000;
    break;
  case 0x10120:
    v = 1;
    break;
  case 0x20000:
    v = 0x30000;
    break;
  case 0x30b60:
    v = 0x6335312a;
    break;
  default:
    return false;
  }
  memcpy(out, &v, n);
  return true;
}
static void toast(uintptr_t u, pengvin_utf8_t t, uint32_t ms) {}
static bool blocked;
static bool actionMemory(uintptr_t addr, uint8_t *out, size_t n) {
  const char *ids[] = {"INPUT_SCRIPT_LT",     "INPUT_SCRIPT_RT",
                       "INPUT_MINIGAME_QUIT", "INPUT_SCRIPT_LB",
                       "INPUT_SCRIPT_RB",     "INPUT_SCRIPT_RIGHT_AXIS_X"};
  uintptr_t v = 0;
  if (addr == 0x1000 + 0xab77bd8)
    v = 0x50000;
  else if (addr == 0x1000 + 0xab77bd4)
    v = 6;
  else if (addr >= 0x50000 && addr < 0x50000 + 6 * 0x160) {
    unsigned i = (addr - 0x50000) / 0x160;
    if ((addr - 0x50000) % 0x160 == 0x128)
      v = action_id(ids[i]);
    else
      v = i < 3 || (blocked && i == 5) ? 2 : 0;
  } else
    return false;
  memcpy(out, &v, n);
  return true;
}
static unsigned sidebarKey;
static bool testSidebar(uintptr_t ctx, uint8_t k, bool down) {
  if (down) assert(!sidebarKey);
  else assert(sidebarKey == k);
  sidebarKey = down ? k : 0;
  return true;
}
static int cancelEdges;
static bool testCancel(uintptr_t ctx, uint8_t k, bool down) {
  assert(k == 27 && down == (cancelEdges % 2 == 0));
  cancelEdges++;
  return true;
}
static bool pointerVisible;
static void showPointer(uintptr_t ctx, bool value) { pointerVisible = value; }
static float pointerX = .7f;
static bool viewPointer(uintptr_t ctx, pengvin_pointer_view_t *v) {
  v->flags = PENGVIN_POINTER_IN_WINDOW;
  v->x = pointerX;
  v->y = .25f;
  v->picture[0] = .1f;
  v->picture[2] = .9f;
  v->picture[3] = 1;
  return true;
}
static void *hoverWorker(void *unused) {
  // A new map worker has no previous thread-local position.
  for (int i = 0; i < 100; i++) {
    pos[0] = .81f;
    pos[1] = .35f;
    advancePointer(0, 0);
    assert(fabsf(pos[0] - .75f) < .0001f && fabsf(pos[1] - .25f) < .0001f);
    pengvin_regs_t r = {0};
    centerMap(0, &r);
    assert(r.rdx == (uintptr_t)pos);
  }
  return NULL;
}
static uint8_t __attribute__((ms_abi))
testCast(uintptr_t view, const float *point, float plane, float *out) {
  assert(point[0] >= 0 && point[0] <= 1 && point[1] >= 0 && point[1] <= 1);
  out[0] = point[0] * 10000;
  out[1] = -point[1] * 10000;
  return 1;
}
static void testDrag(void) {
  int oldTab = tab, oldX = px, oldY = py, oldW = screenW, oldH = screenH;
  tab = 1;
  py = 591;
  screenW = 2000;
  screenH = 1000;
  for (int n = 0; n <= 10; n++) {
    px = 24 + (396 * n + 5) / 10;
    settingsClick();
    assert(panSpeed == n);
    float delta[4] = {0};
    pos[0] = pos[1] = .5f;
    assert(projectDrag(testCast, 1, 0, 20, 10, delta));
    scaleDrag(delta, panSpeed);
    assert(fabsf(delta[0] + 10 * n) < .01f && fabsf(delta[1] - 10 * n) < .01f);
    pixelDrag(0, .01f, 20, 10, delta);
    assert(delta[0] == -50 && delta[1] == 25);
    pos[0] = pos[1] = .003f;
    assert(projectDrag(testCast, 1, 0, 20, 10, delta));
  }
  px = 538;
  settingsClick();
  assert(panSpeed == 7);
  tab = oldTab;
  px = oldX;
  py = oldY;
  screenW = oldW;
  screenH = oldH;
  drag = 0;
}
static void testAbsolute(void) {
  api.input.set_cursor_visible = showPointer;
  api.input_more.pointer_view = viewPointer;
  mapPointerOwner(true);
  assert(pointerVisible);
  for (int i = 0; i < 100; i++) {
    int x = i % 2 ? 500 : -500, y = 200;
    sampleFreePointer(&x, &y, false);
    assert(x == 0 && y == 0);
    assert(advancePointer(x, y));
    assert(fabsf(pos[0] - .75f) < .0001f && fabsf(pos[1] - .25f) < .0001f);
  }
  followCursor = true;
  pthread_t worker;
  assert(!pthread_create(&worker, NULL, hoverWorker, NULL));
  assert(!pthread_join(worker, NULL));
  requestMapCenter();
  assert(consumeMapCenter());
  int x = 0, y = 0;
  sampleFreePointer(&x, &y, false);
  assert(!advancePointer(x, y));
  pointerX = .6f;
  sampleFreePointer(&x, &y, false);
  assert(x < 0 && advancePointer(x, y));
  assert(fabsf(pos[0] - .625f) < .0001f);
  mapPointerOwner(false);
  assert(!pointerVisible);
  api.input.set_cursor_visible = NULL;
  api.input_more.pointer_view = NULL;
}
static void exercises(void) {
  api.natives.invoke = invoke;
  api.toast = toast;
  assert(action_id("INPUT_CONTEXT_RT") == 0x07b8beaf);
  menu = false;
  api.title_base = 0x1000;
  api.memory.read = prompts;
  api.title_image_size = 0xab80000;
  touch = true;
  gymMode = 0;
  api.memory.read = actionMemory;
  assert(gymActions());
  blocked = true;
  assert(!gymActions());
  api.memory.read = prompts;
  assert(jf_input_v7(2) >> 16 == 0x807d);
  assert(binds[LOCOPEN][39] && binds[LOCCLOSE][37] && binds[LOCUP][38] &&
         binds[LOCDOWN][40]);
  api.input_ext.inject_key = testCancel;
  assert(!mapKey(39, true) && legend);
  assert(mapKey(37, true) && !legend);
  assert(mapKey(37, true) && cancelEdges == 1);
  assert(mapKey(37, false) && cancelEdges == 2);
  assert(!mapKey(37, true) && !mapKey(27, true));
  assert(!mapKey(39, true) && legend);
  assert(!mapKey(27, true) && !legend && cancelEdges == 2);
  api.input_ext.inject_key = testSidebar;
  assert(blockMapMovement('A',true) && !sidebarKey);
  assert(blockMapMovement('A',false));
  for (int mode = 1; mode >= 0; --mode) {
    cursorMode = mode;
    if (mode) {
      assert(blockMapMovement('D',true) && sidebarKey==39 && legend);
      assert(blockMapMovement('D',false) && !sidebarKey);
    } else {
      assert(!blockMapMovement('D',true));
      assert(!mapKey(39,true) && legend);
    }
    for (const char *k="WS"; *k; ++k) {
      followCursor = true;
      assert(blockMapMovement(*k,true) && sidebarKey==(*k=='W'?38:40));
      assert(!followCursor && blockMapMovement(*k,true));
      assert(blockMapMovement(*k,false) && !sidebarKey);
    }
    assert(blockMapMovement('A',true) && sidebarKey==27 && !legend);
    jf_input_v7(0);
    assert(blockMapMovement('A',false) && !sidebarKey);
    assert(!blockMapMovement('W',true));
    jf_input_v7(2);
  }
  cursorMode = true;
  api.input_ext.inject_key = NULL;
  for (const char *k = "WASD"; *k; k++) {
    assert(blockMapMovement(*k, true));
    cursorMode = false;
    assert(blockMapMovement(*k, false));
    assert(!blockMapMovement(*k, true));
    cursorMode = true;
  }
  assert(!blockMapMovement(39, true) && !blockMapMovement(27, true));
  assert(!blockMapMovement('W', false));
  menu = true;
  assert(!blockMapMovement('A', true));
  menu = false;
  jf_input_v7(0);
  assert(!blockMapMovement('S', true));
  jf_input_v7(2);
  pengvin_regs_t regs = {0};
  assert(consumeMapCenter());
  testDrag();
  testAbsolute();
  requestMapCenter();
  assert(consumeMapCenter());
  screenW = 2000;
  screenH = 1000;
  for (unsigned arrow = 37; arrow <= 40; arrow++) {
    moveMapCursor(540, -240);
    followCursor = true;
    regs.rdx = 0;
    centerMap(0, &regs);
    assert(regs.rdx == (uintptr_t)pos);
    mapMotion(60, 40, true, 1);
    assert(!mapKey(arrow, true));
    regs.rdx = 0;
    centerMap(0, &regs);
    assert(!regs.rdx && consumeMapCenter());
    assert(pos[0] == .5f && pos[1] == .5f && !followCursor);
    assert(!mapDX && !mapDY && !panX && !panY && !zoomSteps);
    assert(!consumeMapCenter());
    if (legend) {
      mapKey(37, true);
      assert(consumeMapCenter());
    }
  }
  moveMapCursor(200, -100);
  assert(fabsf(pos[0] - .6f) < .0001f && fabsf(pos[1] - .4f) < .0001f);
  cursorMode = false;
  followCursor = true;
  centerMap(0, &regs);
  assert(!regs.rdx);
  cursorMode = true;
  jf_input_v7(0);
  mapSeen = milliseconds();
  assert(mouse(0, 0, 0, 0, 0));
  assert(mouse(0, 0, 20, -5, 0));
  assert(mouse(0, 0, 0, 0, 0));
  assert(atomic_exchange(&mapDX, 0) == 20 && atomic_exchange(&mapDY, 0) == -5);
  assert(mouse(0, 1, 0, 0, 0));
  assert(mouse(0, 1, 20, 10, 1));
  assert(mouse(0, 0, 0, 0, 0));
  assert(!pendingPin && panX == 20 && panY == 10 && zoomSteps == 1);
  mouse(0, 1, 0, 0, 0);
  mouse(0, 0, 0, 0, 0);
  assert(pendingPin == 13);
  pendingPin = 0;
  mapSeen = 0;
  liftTick(.016);
  assert(gymActive);
  api.title_base = 0;
  touch = false;
  liftTick(1.5);
  assert(!gymActive);
  jf_input_v7(1);
  for (int j = 0; j < 180; j++) {
    liftTick(.016);
    assert(gymActive);
  }
  jf_input_v7(0);
  liftTick(1);
  assert(!gymActive);
  assert(!key(0, 0x73, true, 0, 0));
  jf_input_v7(1);
  liftTick(.016);
  assert(gymActive);
  assert(mouse(0, 2, 0, 0, 0));
  liftTick(.016);
  assert(force[0] == .1f);
  Surface meter={.width=1920,.height=1080,.text=draw,.rect=rect};
  drawPanel(0,&meter);
  assert(fillHeight==0 && fillY==583);
  mouse(0, 2, 0, -90, 0);
  liftTick(.016);
  assert(liftMeter > 0);
  drawPanel(0,&meter);
  assert(fillY < 583 && fabsf(fillY+fillHeight-583)<.01f);
  assert(force[0] == 1 && force[1] == 1);
  assert((jf_input_v7(1) & 65535) == 65535);
  assert(liftMeter > 0 && liftMeter < 750);
  mouse(0, 3, 0, 125, 0);
  liftTick(.016);
  assert(force[0] == .05f && force[4] == 1);
  mouse(0, 2, 0, 150, 0);
  liftTick(.016);
  assert(force[1] == 0 && force[4] == 0);
  drawPanel(0,&meter);
  assert(fillY==583 && fillHeight>0);
  key(0, 'E', true, 0, 0);
  liftTick(.016);
  assert(force[4] == 1);
  mouse(0, 0, 0, 0, 0);
  liftTick(.016);
  assert(!force[4] && !force[0] && !force[1]);
  jf_input_v7(0);
  gymMode = 2;
  liftTick(.016);
  sent = 0;
  assert(!mouse(0, 2, 0, 12, 0));
  liftTick(.016);
  assert(!sent && !liftMeter && !grip);
  puts("Grip, lift, controlled descent, drop, LMB/E and release passed");
}

static int find(const char *id) {
  for (int r = 0; r < savedRows; r++)
    if (isid(rows[r], id))
      return r;
  assert(0);
  return -1;
}
static void assignAndConfirm(enum operation op, const char *key) {
  changeBinding(op,key);
  if(bindingWarning.groups) panelkey(13);
}
static void pressAt(int x, int y) { pointer(x - px, y - py, 1, 0); }

static unsigned tileW[5], tileH[5], created, pixels;
static uint32_t createTile(uintptr_t u, uint32_t w, uint32_t h) {
  assert(w <= 2048 && h <= 2048 && created < 4);
  tileW[++created] = w;
  tileH[created] = h;
  return created;
}
static int updateTile(uintptr_t u, uint32_t id, const uint8_t *data, size_t len,
                      uint32_t stride) {
  assert(data && len == (tileH[id] - 1) * stride + 4 * tileW[id]);
  return 1;
}
static int drawTile(uintptr_t u, uint32_t id, float x, float y, float w,
                    float h, float r, float g, float b, float a) {
  assert(tileW[id] == w && tileH[id] == h);
  pixels += w * h;
  return 1;
}
static void destroyTile(uintptr_t u, uint32_t id) {}
static bool copyIcon(uintptr_t addr, uint8_t *out, size_t n) {
  memcpy(out, (void *)addr, n);
  return true;
}
static const char *expectedClass;
static uintptr_t __attribute__((ms_abi))
inspectDefinition(uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d,
                  uintptr_t e, uintptr_t arg) {
  assert(a == 1 && b == 2 && c == 3 && d == 4 && e == 5);
  IconString *node = (IconString *)((IconValue *)arg)->node;
  assert(node->length == strlen(expectedClass) &&
         !memcmp((void *)node->text, expectedClass, node->length));
  return 77;
}
static void testRingPrompt(void) {
  api.memory.read = copyIcon;
  originalDefinition = (uintptr_t)inspectDefinition;
  for (int active = 0; active < 2; active++) {
    hot = active;
    const char *names[] = {"rico:input_icons::Main_Button_1017",
                           "rico:ui.input_icons::Main_Button_1144",
                           "rico:input_icons::Main_Button_1026",
                           "rico:input_icons::Main_Button_1016",
                           "input_icons.Main_Button_12",
                           "rico:other::Main_Button_1017"};
    for (int i = 0; i < 6; i++) {
      IconString node = {
          .text = (uintptr_t)names[i], .length = strlen(names[i]), .refs = 5};
      IconValue value = {.type = 12, .node = (uintptr_t)&node};
      expectedClass = active && i < 2 ? (i ? "ui.input_icons.Main_Button_815" :
          "input_icons.Main_Button_815") : names[i];
      assert(ringDefinition(1, 2, 3, 4, 5, (uintptr_t)&value) == 77);
      assert(node.text == (uintptr_t)names[i] && node.refs == 5 &&
             value.node == (uintptr_t)&node);
    }
  }
  hot = false;
  for (int i = 0; i < 4; i++) {
    const char *name = i < 2 ? "rico:input_icons::Main_Button_1035" :
                              "rico:input_icons::Main_Button_1127";
    IconString node = {.text=(uintptr_t)name,.length=strlen(name),.refs=5};
    IconValue value = {.type=12,.node=(uintptr_t)&node};
    gymMode = i == 1 ? 2 : 0;
    gymActive = true;
    workoutScreen = cardio = i == 2;
    meterAt = milliseconds();
    expectedClass = i == 0 ? "input_icons.Main_Button_810" :
                    i == 2 ? "input_icons.Main_Button_814" : name;
    assert(ringDefinition(1,2,3,4,5,(uintptr_t)&value) == 77);
  }
  meterAt = 0;
  gymActive = false;
  api.memory.read = NULL;
  originalDefinition = 0;
  puts("Stock WASD, mouse, gym trigger and icon restoration passed");
}
static unsigned mapCalls;
static bool mapInvoke(uint64_t h, const uint64_t *args, size_t n, uint64_t *out,
                      size_t nr) {
  assert(args[0] == 0 && args[1] == action_id("INPUT_MAP"));
  if (h == 0x6A8DA5B50C5DE432ULL) {
    assert(n == 2);
    out[0] = mapCalls > 0;
    return true;
  }
  assert(h == 0x045C4FA1175DA798ULL && n == 3 && args[2] == 0x3f800000u);
  mapCalls++;
  return true;
}
static int viewEdges;
static bool mockView(unsigned button, unsigned kind, float value) {
  bool down = !(viewEdges++ % 2);
  assert(button == 0x300e && kind == (down ? 7 : 11) &&
         value == (down ? 1.f : 0.f));
  return true;
}
int main() {
  assert(idsCtx[GAMEUP] == action_id("INPUT_GAME_MENU_UP"));
  assert(idsCtx[SHUTTER] == action_id("INPUT_VIEWFINDER_TAKE_PHOTO"));
  assert(idsCtx[VIEWENTER] == action_id("INPUT_VIEWFINDER_ENTER"));
  unsigned apps = (1u << PHONEOPEN) | (1u << GAMEUP);
  assert(phoneMenu(apps | (1u << SHUTTER) | (1u << VIEWENTER)));
  assert(!phoneMenu(apps | (1u << SHUTTER)));
  assert(phoneMenu(apps));
  assert(!phoneMenu((1u << PHONEOPEN)));
  assert(!phoneMenu((1u << GAMEUP)));
  assert(!phoneMenu(0));
  testRingPrompt();
  loadprofile();
  snapshot();
  assert(binds[TAKEBEER]['F']);
  assert(primary[PHONELEFT]==37 && primary[PHONERIGHT]==39 && primary[PHONEDOWN]==40);
  assert(primary[PHONEUP]==38 && primary[PHONEACCEPT]==13);
  assert(primary[FIREKEY]==124 && primary[AIMKEY]==125);
  assert(primary[GALLERYKEY]=='H' && primary[WHEELIE]==17 && primary[MOTOLEAN]==16);
  assert(primary[CARAIM]==125 && primary[INSPECTHOLD]==124);
  assert(primary[CAMIN]==38 && primary[CAMOUT]==40);
  assert(primary[FILTERNEXT]==129 && primary[FILTERPREV]==130);
  assert(binds[THROWKEY][124] && binds[BREAKKEY]['G'] && !binds[BREAKKEY][124]);
  assert(owner[find("JF_THROW")] != owner[find("JF_BREAK_OPEN")]);
  assert(idsCtx[BIKEBRAKE] == action_id("INPUT_VEH_PUSHBIKE_FRONT_BRAKE"));
  assert(binds[PAUSEKEY][27]);
  assert(binds[FRONTSELECT][13]);
  assert(binds[OPENMAP]['M']);
  playing = true;
  for (int i = 0; i < 3; i++) {
    contextKey('M', true, 0);
    assert(requested);
    contextKey(27, true, 0);
    assert(!requested);
  }
  playing = false;
  assert(idsCtx[MAPINPUT] == action_id("INPUT_MAP"));
  unsigned play = 0x1f9, pause = 0x1d8, opened = 0x126;
  assert(!mapPulse(play, 400) && mapPulse(play, 55) == 1 &&
         mapPulse(play, 515) == 2 && mapPulse(play, 1005) == 3);
  assert(!mapPulse(play, 600) && !mapPulse(play, 2000));
  for (long ms = 0; ms < 2100; ms++) {
    assert(!mapPulse(pause, ms) && !mapPulse(opened, ms));
  }
  playing = true;
  mapContext = play;
  assert(!contextKey('M', true, 0));
  long begin = requested;
  assert(begin && !contextKey(112, true, 0) && requested == begin);
  assert(!contextKey('W', true, 0) && requested == begin);
  contextKey(27, true, 0);
  assert(!requested);
  api.natives.invoke = mapInvoke;
  requested = 10000;
  unsigned active = play | (1u << MAPINPUT);
  // A retry on the same poll as the physical key can swallow a single tap.
  for (long ms = 0; ms < 45; ++ms) {
    mapViewPoll(active, 10000 + ms, mockView);
    assert(!mapPulse(active, ms) && !viewEdges);
  }
  mapViewPoll(active, 10051, mockView);
  mapViewPoll(active, 10075, mockView);
  assert(viewEdges == 1);
  mapViewPoll(opened, 10190, mockView);
  mapViewPoll(active, 10510, mockView);
  assert(viewEdges == 2);
  mapViewPoll(active, 11001, mockView);
  requested = 0;
  mapViewPoll(active, 11017, mockView);
  assert(viewEdges == 4);
  requested = 20000;
  mapContext = play;
  mapRetry(20400);
  mapRetry(20510);
  mapRetry(20600);
  assert(mapPressAt == 20600 && mapSeen == 0 && !onMap());
  mapViewPoll(active, 21010, mockView);
  assert(viewEdges == 5);
  mapSeen = milliseconds();
  mapViewPoll(active, 21030, mockView);
  assert(viewEdges == 6 && onMap());
  mapSeen = 0;
  mapContext = pause;
  mapRetry(21040);
  mapContext = opened;
  mapRetry(21510);
  assert(mapCalls == 1);
  requested = 0;
  api.natives.invoke = NULL;
  playing = false;
  mapContext = 0;
  puts("0.3.3 map context replay, WASD, F1 and cancel passed");
  {
    float x, y;
    for (int i = 0; i < 4; i++) {
      int k = "WASD"[i];
      assert(!contextKey(k, true, 0));
      hot = true;
      assert(contextKey(k, true, 0) && moving[k]);
      hot = false;
      assert(contextKey(k, false, 0) && !moving[k]);
      ringAxes(1 << i, &x, &y);
      assert((x == (int[]){0, -1, 0, 1}[i] && y == (int[]){-1, 0, 1, 0}[i]));
    }
    ringAxes(9, &x, &y);
    assert(x > 0 && y < 0 && fabsf(x * x + y * y - 1) < .001f);
    ringAxes(15, &x, &y);
    assert(!x && !y);
    puts("Map fallback and hotwire tests passed");
  }
  assert(owner[find("0xc70bfbb8")]==owner[find("INPUT_MELEE_ATTACK_HOLD_ON")]);
  assert(owner[find("0xed3bb0ff")]==owner[find("INPUT_PHONE_NOTIFICATION_REJECT")]);
  assert(owner[find("INPUT_SCRIPT_RB")]!=owner[find("INPUT_SWITCH_CHARACTER")]);
  assert(owner[find("INPUT_COVER_AIM")]!=owner[find("INPUT_COVER")]);
  assert(strstr(rows[find("INPUT_COVER_AIM")],"unless RICO_RADIO_WHEEL_OPEN"));
  int prev = owner[find("0xb8cf12de")];
  assert(prev==owner[find("INPUT_HUD_QUICK_SELECT_AUDIO_SELECTION_PREV")]);
  assert(visible(prev) && section[prev] == 4 && binds[RADIOPREV][124]);
  assert(uses(owner[find("INPUT_SWITCH_CHARACTER")],"LeftClick"));
  assert(visible(owner[find("INPUT_SCRIPT_RB")]));
  assert(uses(owner[find("INPUT_SCRIPT_RB")],"F4"));
  assert(uses(owner[find("INPUT_MAP_POI")],"F6"));
  assert(retiredControl("INPUT_ACCURATE_AIM = Mouse5"));
  carMenu=true;
  settingsStart=milliseconds()-300;
  assert(radioClicks(milliseconds(),1,1) && previousUntil>milliseconds());
  settingsStart=0;
  assert(radioClicks(milliseconds(),0,0) && !radioOwned);
  carMenu=false;
  sel=prev;
  slot=0;
  assignAndConfirm(REPLACE,"Tab");
  snapshot();
  assert(binds[RADIOPREV][9]);
  assert(!contextKey(9, true, 0));
  carMenu = true;
  settingsStart = milliseconds() - 300;
  assert(contextKey(9, true, 0) && previousUntil > milliseconds());
  assert(!contextKey('E', true, 0) && !contextKey('R', true, 0));
  settingsStart = 0;
  assert(contextKey(9, false, 0));
  assert(!contextKey(9, true, 0));
  sel = prev;
  slot = 0;
  assignAndConfirm(REPLACE, "K");
  snapshot();
  assert(!binds[RADIOPREV][9] && binds[RADIOPREV]['K']);
  assert(strstr(rows[find("INPUT_HUD_QUICK_SELECT_AUDIO_SELECTION_PREV")],"K if RICO_RADIO_WHEEL_OPEN"));
  settingsStart = milliseconds() - 300;
  assert(contextKey('K', true, 0) && contextKey('K', false, 0));
  settingsStart = 0;
  assignAndConfirm(RESET, "");
  snapshot();
  assert(binds[RADIOPREV][124]);
  sel = 0;
  puts("Vehicle previous option, remap and release tests passed");
  assert(radioStep(1) == 1 && radioStep(-1) == -1);
  settingsStart = 1000;
  carMenu = true;
  assert(!radioScroll(1100, 1));
  assert(radioScroll(1200, 1) && radioAxis == 1);
  assert(!radioScroll(1300, 0) && !radioAxis);
  assert(radioScroll(1400, -1) && radioAxis == -1);
  settingsStart = 0;
  assert(!radioScroll(1410, 1) && !radioAxis);
  carMenu = false;
  int standard = size;
  printf("Profile lines %d, standard %d, all %d, caps %d\n", savedRows - 2,
         standard, count, LEN(caps));
  assert(safe && size > 80 && size <= 180 && LEN(caps) == 104);
  int focusAction = owner[find("INPUT_SPECIAL_ABILITY_ACTION")];
  assert(focusAction && !strcmp(names[focusAction], "Focus mode / Action") &&
         uses(focusAction, "CapsLock"));
  assert(!owner[find("INPUT_SPECIAL_ABILITY")] &&
         !owner[find("INPUT_SPECIAL_ABILITY_EXIT")]);
  for (int i = 1; i <= count; i++)
    assert(strcmp(names[i], "Focus mode / Toggle"));
  assert(uses(focusAction, "F10"));
  sel = focusAction;
  slot = 1;
  assignAndConfirm(REPLACE, "F11");
  assert(uses(sel, "F11") && !uses(sel, "F10"));
  assert(!strcmp(rows[find("INPUT_SPECIAL_ABILITY")], "INPUT_SPECIAL_ABILITY = CapsLock unless INPUT_MAP_MENU_OPTION, F11"));
  assert(!strcmp(rows[find("INPUT_SPECIAL_ABILITY_EXIT")], "INPUT_SPECIAL_ABILITY_EXIT = CapsLock, F11"));
  assignAndConfirm(RESET, "");
  assert(uses(sel, "F10"));
  puts("Focus secondary synced and reset, Toggle absent from catalog");
  for (int r = 2; r < savedRows; r++) {
    if (isid(rows[r], "INPUT_SPECIAL_ABILITY") ||
        isid(rows[r], "INPUT_SPECIAL_ABILITY_EXIT"))
      continue;
    if (isid(rows[r], "PAD_DPAD_UP") || !strcmp(rows[r], "# Reserved for older profiles") ||
        !strcmp(rows[r], "# Vehicle settings opens the combined menu.")) continue;
    assert(owner[r] && def[r] >= 0);
    assert(!strcmp(rows[r], defaults[def[r]]));
  }
  for (int i = 1; i <= count; i++)
    assert(!strstr(names[i], "0x") && !strchr(names[i], '_'));
  hot = true;
  Surface rings = {.width = 2560, .height = 1440, .text = draw, .rect = rect};
  for (int i = 0; i < 4; i++)
    snprintf(cue[i], 24, "%s", label(primary[dirs[i]]));
  overlay(0, &rings);
  assert(!labels && !keyRects); // RICO draws the moving cue once.
  hot = false;
  labels = 0;
  menu = true;
  Surface o = {.width = 1920, .height = 1080, .text = draw, .rect = rect};
  overlay(0, &o);
  assert(visible(owner[find("INPUT_MAP_MENU_RIGHT")]) &&
         visible(owner[find("0x7b247722")]));
  assert(uses(owner[find("0x7b247722")], "G") &&
         uses(owner[find("INPUT_ENTER")], "F"));
  assert(owner[find("0x7b247722")] != owner[find("0x0dfbe25b")]);
  assert(owner[find("INPUT_MAP_MENU_OPTION")] !=
         owner[find("INPUT_MAP_MENU_EXTRA_OPTION")]);
  assert(labels > 100 && nhits == 111);
  for (int j = 0; j < 4; j++) {
    char k[2] = {"WASD"[j], 0};
    choose(k);
    assert(total == 2 && movement(sel));
  }
  pressAt(823, 341);
  assert(!strcmp(selected, "Space") && total > 7);
  int target = detail[1];
  pressAt(915, 469);
  assert(sel == target);
  pressAt(730, 446);
  assert(!strcmp(selected, "LeftClick"));
  int enter=actionGroup("INPUT_ENTER"), drop=actionGroup("INPUT_DROP");
  jump(drop);
  changeBinding(REPLACE,"F");
  assert(bindingWarning.vehicle && uses(drop,"R") && !uses(drop,"F"));
  overlay(0,&o);
  pressAt(warningX()+50,488);
  assert(!bindingWarning.groups && uses(drop,"R"));
  jump(enter);
  changeBinding(REPLACE,"R");
  assert(bindingWarning.vehicle && uses(enter,"F"));
  panelkey(27);
  assert(!bindingWarning.groups && uses(enter,"F"));
  jump(drop);
  slot=1;
  changeBinding(REPLACE,"F");
  assert(bindingWarning.vehicle);
  pressAt(warningX()+400,488);
  assert(!bindingWarning.groups && uses(drop,"F") && uses(drop,"R"));
  assignAndConfirm(RESET,"");
  jump(owner[find("INPUT_SCRIPT_RDOWN")]);
  changeBinding(REPLACE,"F");
  assert(!bindingWarning.vehicle && bindingWarning.groups>=5 && !uses(sel,"F"));
  panelkey(27);
  assert(!uses(sel,"F"));
  puts("Shared binding popup, alternate assignment, cancel and confirm passed");
  int trunk = owner[find("0x55b98c7d")];
  int equip = owner[find("0xca856cec")],
      cycle = owner[find("INPUT_SELECT_NEXT_WHEEL")];
  assert(trunk==owner[find("INPUT_CONTEXT")] && visible(trunk) && uses(trunk, "E") && !uses(trunk,"F") && uses(equip, "E") &&
         uses(cycle, "R") && !uses(cycle, "E"));
  assert(owner[find("INPUT_HUD_QUICK_SELECT_NEXT_WHEEL")] == cycle);
  memcpy(nextRows,rows,sizeof rows);
  strcpy(nextRows[find("0xf2bb78bb")],"0xf2bb78bb = E, F");
  strcpy(nextRows[find("INPUT_CONTEXT")],"INPUT_CONTEXT = K");
  assert(syncInteract(nextRows) && !syncInteract(nextRows));
  assert(!strcmp(nextRows[find("0xf2bb78bb")],"0xf2bb78bb = K"));
  assert(!strcmp(nextRows[find("INPUT_CONTEXT_SECONDARY")],"INPUT_CONTEXT_SECONDARY = F"));
  jump(trunk);
  assignAndConfirm(REPLACE, "L");
  int primaryRows=0;
  for(int r=0;r<savedRows;r++) if(owner[r]==trunk) {
    assert(!strcmp(strstr(rows[r]," = ")," = L"));
    primaryRows++;
  }
  assert(primaryRows==13 && !uses(trunk,"E") && !uses(trunk,"F"));
  assert(!strcmp(rows[find("INPUT_ENTER")],"INPUT_ENTER = F"));
  assert(!strcmp(rows[find("INPUT_GAME_MENU_OPTION")],"INPUT_GAME_MENU_OPTION = F"));
  assert(uses(trunk, "L") &&
         strstr(rows[find("INPUT_OPEN_VEHICLE_TRUNK_MENU")], "= Tab"));
  assignAndConfirm(RESET, "");
  jump(owner[find("INPUT_OPEN_VEHICLE_TRUNK_MENU")]);
  assert(keyCount[sel] == 1 && uses(sel, "Tab"));
  assignAndConfirm(REPLACE, "J");
  assert(strstr(rows[find("0xc294bf44")], "= J"));
  assignAndConfirm(RESET, "");
  jump(cycle);
  assignAndConfirm(REPLACE, "E");
  assert(uses(equip, "R") && uses(cycle, "E"));
  assignAndConfirm(RESET, "");
  assert(uses(equip, "E") && uses(cycle, "R"));
  jump(equip);
  assignAndConfirm(REPLACE, "R");
  assert(uses(equip, "R") && uses(cycle, "E"));
  assignAndConfirm(REPLACE, "E");
  assert(uses(cycle, "R"));
  assignAndConfirm(REPLACE, "L");
  assert(strstr(rows[find("0xca856cec")], "L if RICO_WEAPON_WHEEL_OPEN"));
  assert(strstr(rows[find("0xCA856CEC")], "R unless RICO_WEAPON_WHEEL_OPEN"));
  assignAndConfirm(RESET, "");
  strcpy(query, "PUT ON");
  filter();
  assert(sel == equip);
  jump(owner[find("INPUT_MAP")]);
  assert(uses(sel, "M") && uses(sel, "F1") && owner[find("PAD_VIEW")] != sel);
  jump(owner[find("JF_THROW")]);
  assignAndConfirm(REPLACE,"T");
  assert(primary[THROWKEY]=='T' && !binds[THROWKEY][124] && primary[FIREKEY]==124);
  assignAndConfirm(RESET,"");
  assert(primary[THROWKEY]==124);
  int fire = owner[find("INPUT_ATTACK")];
  jump(fire);
  assignAndConfirm(REPLACE, "W");
  assert(strstr(info, "Movement") && uses(sel, "LeftClick"));
  assignAndConfirm(REPLACE, "J");
  assert(strstr(rows[find("INPUT_ATTACK")], "INPUT_ATTACK = J"));
  assert(strstr(rows[find("PAD_R2")], "= J"));
  assert(strstr(rows[find("INPUT_VEH_ATTACK")], "LeftClick"));
  assignAndConfirm(RESET, "");
  assert(!changed[sel]);
  pressAt(42, 120);
  for (char *s = "PHONE"; *s; s++)
    panelkey(*s);
  assert(size >= 3 && contains(names[sel], "phone"));
  pressAt(355, 232 + rowY[sel] + 15);
  assert(edit);
  panelkey('J');
  assert(strstr(rows[find("INPUT_PHONE")], "J^"));
  assignAndConfirm(RESET, "");
  int hand = owner[find("INPUT_VEH_HANDBRAKE")];
  jump(hand);
  assert(num[hand] == 2);
  int y = 232 + rowY[hand] - offset + 19;
  pressAt(425, y);
  assert(edit && slot == 1);
  panelkey('K');
  assert(uses(sel, "K") &&
         strstr(rows[find("INPUT_VEH_HANDBRAKE_ALT")], "Space, K"));
  pointer(425 - px, y - py, 2, 0);
  assert(!uses(sel, "K") && uses(sel, "Space"));
  pressAt(540, y);
  assert(!keyCount[sel]);
  pressAt(509, y);
  if(bindingWarning.groups) panelkey(13);
  assert(uses(sel, "Space") && !changed[sel]);
  jump(owner[find("INPUT_VEH_HORN")]);
  slot = 1;
  assignAndConfirm(REPLACE, "P");
  assert(strstr(rows[find("INPUT_VEH_HORN")],
                "INPUT_VEH_HORN = E, P"));
  assignAndConfirm(RESET, "");
  pressAt(410, 81);
  assert(tab == 3);
  pressAt(450, 150);
  assert(advanced && size == count);
  pressAt(52, 80);
  assert(tab == 0);
  for (int r = 2; r < savedRows; r++)
    if (owner[r])
      assert(!strcmp(rows[r], defaults[def[r]]));
  for (int i = 1; i <= count; i++) {
    jump(i);
    overlay(0, &o);
    assert(sel == i);
  }
  for (int j = 1; j <= 4; j++) {
    tab = j;
    overlay(0, &o);
  }
  tab = 0;
  tab = 1;
  pressAt(420, 160);
  assert(step == 150);
  pressAt(530, 162);
  assert(step == 70);
  pressAt(421, 302);
  assert(opacity == 100);
  pressAt(530, 302);
  assert(opacity == 90);
  tab = 0;
  for (int i = 1; i <= count; i++) {
    jump(i);
    int initialCount = keyCount[i];
    slot=0;
    assignAndConfirm(REPLACE,"Mouse5");
    if(!uses(i,"Mouse5")) fprintf(stderr,"mouse binding failed %s: %s\n",names[i],info);
    assert(uses(i,"Mouse5"));
    assignAndConfirm(RESET,"");
    assert(keyCount[i]==initialCount);
    if (keyCount[i] == 1) {
      slot = 1;
      assignAndConfirm(REPLACE, "F12");
      assert(uses(i, "F12"));
    }
    assignAndConfirm(CLEAR, "");
    assert(keyCount[i] == 0);
    assignAndConfirm(RESET, "");
    assert(keyCount[i] == initialCount && !changed[i]);
  }
  char sharedFile[4200];
  snprintf(sharedFile, sizeof sharedFile, "%s.test-export", path);
  assert(shareBindings(sharedFile, false));
  assert(shareBindings(sharedFile, true));
  for (int r = 0; r < savedRows; r++) assert(!strcmp(nextRows[r], rows[r]));
  unlink(sharedFile);
  jump(owner[find("INPUT_SCRIPT_RDOWN")]);
  assignAndConfirm(REPLACE, "F");
  snapshot();
  assert(binds[LIFT]['F'] && !binds[LIFT]['E']);
  assignAndConfirm(RESET, "");
  snapshot();
  exercises();
  menu = true;
  pengvin_overlay_t hd = {.width = 2560,
                          .height = 1440,
                          .canvas_create = createTile,
                          .canvas_update = updateTile,
                          .canvas_draw = drawTile,
                          .canvas_destroy = destroyTile};
  overlay(0, &hd);
  assert(created == 2 && pixels == 2560 * 1440);
  created = pixels = 0;
  hd.width = 3840;
  hd.height = 2160;
  overlay(0, &hd);
  assert(created == 4 && pixels == 3840 * 2160);
  puts("Native 1440p, 4K tiles and vehicle radio tests passed");
  puts("Profile grouping, UI navigation, conditional bindings, slot edits and "
       "resets passed");
}
