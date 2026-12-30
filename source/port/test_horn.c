#include "input.c"
#include <assert.h>
static bool e, w, shift;
static int restores, honks, muted, boosts;
static bool pressed(uint8_t k) {
  return k == 'E' ? e : k == 'W' ? w : k == 16 ? shift : false;
}
static bool fakeNative(uint64_t id, const uint64_t *args, size_t n,
                       uint64_t *out, size_t size) {
  switch (id) {
  case 0xF863094301664992ULL:
    assert(n == 3 && args[1] == action_id("INPUT_VEH_HORN") && args[2] == 1);
    muted++;
    break;
  case 0x6471F11FF69D8A77ULL:
  case 0x8F49AC9944BF22DDULL:
    out[0] = 1;
    break;
  case 0xE5D157829F6B52FEULL:
    out[0] = 2;
    break;
  case 0x045C4FA1175DA798ULL:
    if (args[1] == action_id("INPUT_VEH_CAR_BOOST")) { boosts++; break; }
    assert(args[1] == action_id("INPUT_VEH_HORN"));
    honks++;
    break;
  case 0x20040CD6E8318D64ULL:
    assert(args[0] == 2 && args[2] == 0x3f800000);
    restores++;
    break;
  default:
    assert(0);
  }
  return true;
}
int main() {
  api.input.is_key_down = pressed;
  api.natives.invoke = fakeNative;
  binds[HORNKEY]['E'] = binds[FORWARD]['W'] = binds[BOOSTKEY][16] = true;
  e = w = true;
  hornTick();
  assert(!honks);
  mapContext = 1u << VEHACCEL;
  // Mock an already captured capacity, avoiding calls into game memory.
  hornState.vehicle[0] = 2;
  hornState.capacity = 0x3f800000;
  hornTick();
  assert(honks == 1);
  e = false;
  for (int i = 0; i < 3; i++)
    hornTick();
  assert(restores == 1 && !hornState.vehicle[0]);
  hornState.vehicle[0] = 2;
  hornState.capacity = 0x3f800000;
  e = shift = true;
  hornTick();
  assert(restores == 2 && honks == 1 && boosts == 1);
  e = false;
  hornTick();
  assert(boosts == 2 && honks == 1);
  e = false;
  w = false;
  hornTick();
  assert(muted == 1 && honks == 1);
  shift = false;
  hornTick();
  assert(muted == 1);
}
