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
int main(void) {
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
