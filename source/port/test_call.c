#include "input.c"
#include <assert.h>

static bool navigating;
static bool focused(void) { return true; }
static bool readPhone(uintptr_t addr, uint8_t *out, size_t len) {
  uint64_t value;
  switch (addr) {
  case 1 + 0xab77bd8: value = 0x1000; break;
  case 1 + 0xab77bd4: value = 2; break;
  case 0x1128: value = action_id("INPUT_CELLPHONE_ZOOM"); break;
  case 0x1288: value = action_id("INPUT_GAME_MENU_UP"); break;
  case 0x1158: value = 2; break;
  case 0x12b8: value = navigating ? 2 : 0; break;
  default: return false;
  }
  memcpy(out, &value, len);
  return true;
}
static uint32_t prompts[2][22];
static bool readDoor(uintptr_t addr, uint8_t *out, size_t len) {
  uint64_t value;
  switch (addr) {
  case 1 + 0x7bc5dd8: value = 0x1000; break;
  case 0x1000: value = 0x2000; break;
  case 0x1008: value = 0x58; break;
  case 0x100c: value = 2; break;
  case 0x2000: case 0x2058:
    memcpy(out, prompts[addr == 0x2058], len);
    return true;
  default: return false;
  }
  memcpy(out, &value, len);
  return true;
}
int main(void) {
  api.title_base = 1;
  api.title_image_size = 0xab7b118;
  api.memory.read = readDoor;
  prompts[0][0] = 109;
  prompts[0][2] = 0x76a273f9;
  prompts[0][14] = 2;
  prompts[0][19] = 1;
  assert(!breakOpenPrompt());
  prompts[1][0] = 127;
  prompts[1][19] = 1;
  assert(breakOpenPrompt());
  prompts[0][4] = UINT32_MAX;
  assert(!breakOpenPrompt());
  binds[STEER][127] = true;
  assert(!mouse(0, 8, 5, 0, 0));
  assert(!steering);
  assert(!mouse(0, 0, 0, 0, 0));
  mapContext = 1u << VEHACCEL;
  assert(drivingNow());
  binds[STEER][127] = false;
  mapContext = 0;
  for (int vehicle = 0; vehicle <= 1; vehicle++) {
    unsigned ctx = vehicle ? 1u << VEHACCEL : (1u << PLAY) | (1u << PHONE_AVAILABLE);
    for (int i = 0; i < 5; i++) {
      unsigned k = i == 4 ? 'Z' : 37 + i;
      bool expected = vehicle ? i == 0 || i == 1 || i == 3 : i != 0;
      mapContext = ctx;
      assert(gameplayKey(k, true, 0) == expected);
      mapContext = 0;
      assert(gameplayKey(k, false, 0) == expected);
      assert(!gameplayKey(k, true, 0));
    }
    mapContext = ctx;
    hostMap = true;
    assert(!gameplayKey(40, true, 0));
    hostMap = false;
  }
  mapContext = (1u << MINI_ACTION) | (1u << CONTEXT_ACTION);
  binds[DIGITKEY]['R'] = binds[INTERACTKEY]['F'] = true;
  assert(gameplayKey('F', true, 0) && !digitPending);
  assert(gameplayKey('F', false, 0));
  assert(gameplayKey('R', true, 0) && digitPending);
  digitPending = false;
  assert(gameplayKey('R', true, 1) && !digitPending);
  assert(gameplayKey('R', false, 0));
  assert(!gameplayKey(38, true, 0));
  mapContext = 1u << VEHACCEL;
  assert(key(0, 'J', true, 0, 0));
  assert(key(0, 'L', true, 0, 0));
  assert(key(0, 'J', true, 1, 0));
  mapContext = 0;
  assert(key(0, 'J', false, 0, 0));
  assert(key(0, 'L', false, 0, 0));
  assert(!key(0, 'J', true, 0, 0));
  mapContext = 1u << VEHACCEL;
  assignedJ = true;
  assert(!key(0, 'J', true, 0, 0));
  assignedJ = false;
  mapContext = 0;
  api.title_base = 1;
  api.title_image_size = 0xab7b118;
  api.memory.read = readPhone;
  api.input.window_focused = focused;
  phone = true; // A cached phone layer survives the transition.
  for (int i = 0; i < 6; ++i) {
    navigating = !(i % 2);
    touchEnabled = i < 3;
    usleep(25000);
    assert(mouse(0, 0, 8, -5, 0) == navigating);
    assert(phoneContext == navigating);
  }
}
