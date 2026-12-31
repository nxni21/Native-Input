#include "pengvin_mod.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static pengvin_host_api_t api;
#include "hooks.h"
#include "map.h"
static bool equipment(void) { return false; }
static bool hot;
static bool menu, phone, gymActive, workoutScreen;
static int gymMode;
static bool cardio, movingIcon, weightMode, treadmillEnabled;
static long dialSeen;
static bool meterVisible(void) { return cardio; }
static unsigned cardioCap;
static bool pinCandidate;
static bool recentDial(void) { return false; }
#include "ring_prompt.h"
static bool readmem(uintptr_t a, uint8_t *p, size_t n) {
  memcpy(p, (void *)a, n);
  return true;
}
static int __attribute__((ms_abi)) original(int a, int b, int c, int d, int e) {
  return a + b + c + d + e;
}
static uint32_t check(uintptr_t ctx, const pengvin_detour_desc_t *d,
                      uint64_t *h) {
  assert(d->target != api.title_base + 0x530d5e0);
  assert(!memcmp((void *)d->target, d->expected, d->expected_len));
  *d->out_original = (uintptr_t)original;
  return 0;
}
static uint32_t remove_hook(uintptr_t c, uint64_t h) { return 0; }
static bool staged, camera;
static bool checkCall(uintptr_t ctx, uintptr_t site, uintptr_t target,
                      pengvin_hook_callback_fn before,
                      pengvin_hook_callback_fn after, uintptr_t user,
                      const uint64_t *gate, bool skip) {
  if (site == api.title_base + 0x2322ec3) {
    assert(target == api.title_base + 0x2324020 && !before &&
           after == mapUpdate && !skip && !camera);
    return camera = true;
  }
  assert(site == api.title_base + 0x2323392 &&
         target == api.title_base + 0x23246d0);
  assert(before == centerMap && !after && !skip && !staged);
  staged = true;
  return true;
}
int main(int argc, char **argv) {
  FILE *f = fopen(argv[1], "rb");
  assert(f);
  unsigned char *base = calloc(1, 0x7000000);
  fseek(f, 0x400, SEEK_SET);
  assert(fread(base + 4096, 1, 0x5f3f966, f) == 0x5f3f966);
  api.title_base = (uintptr_t)base;
  api.title_image_size = 0x7000000;
  api.memory.read = readmem;
  api.detours.install = check;
  api.hooks.stage_call = checkCall;
  api.detours.remove = remove_hook;
  assert(!memcmp(
      base + 0x41c94d0,
      "\x56\x57\x53\x48\x83\xec\x20\x48\x8d\x71\x08\x48\x89\xcb\x48\x89", 16));
  puts("Pad subscriber signature OK");
  // Simulate another mod having already detoured the shared paint pass.
  base[0x530d5e0] = 0xe9;
  touch = install_phone();
  assert(touch && installed == 6);
  assert(install_map() && installed == 6 && staged && camera);
  puts("Map signatures OK");
  assert(installRingPrompt() && installed == 7);
  puts("Ring prompt signatures OK");
  typedef int(__attribute__((ms_abi)) * call)(int, int, int, int, int);
  call fwd = (call)(uintptr_t)entry3;
  assert(fwd(1, 2, 3, 4, 5) == 15);
  puts("Phone signatures and Win64 forwarding OK");
  detach();
}
