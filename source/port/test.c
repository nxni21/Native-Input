#include "pengvin_mod.h"
#include <assert.h>
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
static bool held[256], focused = true;
static bool focus(void) { return focused; }
static bool inject(uintptr_t ctx, uint8_t k, bool down) {
  held[k] = down;
  return true;
}
static void toast(uintptr_t c, pengvin_utf8_t t, uint32_t ms) {}
int main(int argc, char **argv) {
  void *so = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
  assert(so);
  pengvin_mod_entry_fn start = dlsym(so, "pengvin_mod_entry");
  assert(start);
  char dir[4096], log[4200];
  snprintf(dir, sizeof dir, "%s/data", getenv("HOME"));
  snprintf(log, sizeof log, "%s/native-input.log", dir);
  pengvin_host_api_t h = {.size = sizeof h,
                          .toast = toast,
                          .data_dir = {(const uint8_t *)dir, strlen(dir)},
                          .input.window_focused = focus,
                          .input_ext.inject_key = inject};
  pengvin_mod_callbacks_t cb = {0};
  assert(!start(&h, &cb));
  h.abi_version = 1;
  assert(start(&h, &cb));
  assert(!cb.on_mouse(0, 0, 100, 0, 0));
  assert(cb.on_key(0, 0x71, true, 0, 0));
  assert(cb.on_key(0, 39, true, 0, 0));
  assert(cb.on_key(0, 0x71, true, 0, 0));
  // Phone and gym switches moved to F2. No vehicle context means no steering.
  assert(!cb.on_key(0, 0x72, true, 0, 0));
  assert(!cb.on_key(0, 0x73, true, 0, 0));
  assert(!cb.on_mouse(0, 8, -300, 0, 0));
  cb.tick(0, 1, .016, true);
  assert(!held['A']);
  focused = false;
  cb.tick(0, 2, .016, true);
  cb.shutdown(0);
  assert(!held['A']);
  assert(access(log, R_OK) == 0);
  dlclose(so);
  puts("ABI and input tests passed");
}
