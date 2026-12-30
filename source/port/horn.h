// Adapted from JF native-mod/src/nitrous.rs. RICO gives the horn button
// to boost under throttle. Only bridge the missing horn in that case.
static struct {
  uint64_t vehicle[2];
  uint32_t capacity;
  int release;
} hornState;

static bool hornDown(int action) {
  if (binds[action][16] && api.input.is_key_down && api.input.is_key_down(160)) return true;
  if (previous & buttonMask(action))
    return true;
  for (int k = 1; k < 256; k++)
    if ((k < 124 || k > 130) && binds[action][k] && api.input.is_key_down &&
        api.input.is_key_down(k))
      return true;
  return false;
}
static bool hornCall(uint64_t id, const uint64_t *args, int n, uint64_t *out) {
  return api.natives.invoke && api.natives.invoke(id, args, n, out, 4);
}
static bool hornTarget(uint64_t v[4]) {
  uint64_t ped[4] = {}, driver[4] = {}, yes[4] = {};
  if (!hornCall(0x6471F11FF69D8A77ULL, NULL, 0, ped) || !ped[0])
    return false;
  ped[2] = 0;
  if (!hornCall(0xE5D157829F6B52FEULL, ped, 3, v) || !v[0])
    return false;
  v[2] = UINT32_MAX;
  if (!hornCall(0x8F49AC9944BF22DDULL, v, 3, driver) || memcmp(driver, ped, 16))
    return false;
  if (hornState.vehicle[0])
    return !memcmp(v, hornState.vehicle, 16);
  return hornCall(0xCAC43A3DF62352DDULL, v, 2, yes) && (yes[0] & 255);
}
static bool hornSite(unsigned at, unsigned target) {
  unsigned char code[5];
  int32_t offset;
  if (!read_title(api.title_base + at, code, 5) || code[0] != 0xe8)
    return false;
  memcpy(&offset, code + 1, 4);
  return at + 5 + offset == target;
}
static bool hornCapacity(uint64_t *v, uint32_t *bits) {
  uintptr_t b = api.title_base;
  if (!b || !api.memory.read || api.title_image_size < 0x50572a1 ||
      !hornSite(0x4a8819e, 0x4aa94d0) || !hornSite(0x4aa94ef, 0xd35050) ||
      !hornSite(0x4aa94ff, 0x50572a0))
    return false;
  typedef uintptr_t(__attribute__((ms_abi)) * Entity)(const uint64_t *);
  typedef uintptr_t(__attribute__((ms_abi)) * Part)(uint32_t);
  uintptr_t entity = ((Entity)(b + 0xd35050))(v);
  uint32_t index;
  if (!entity || !read_title(entity + 0x9c, (uint8_t *)&index, 4))
    return false;
  uintptr_t part = ((Part)(b + 0x50572a0))(index);
  if (!part || !read_title(part + 0xa8, (uint8_t *)bits, 4))
    return false;
  float value;
  memcpy(&value, bits, 4);
  return isfinite(value) && value > 0;
}
static bool hornSet(uint64_t *v, uint32_t bits) {
  uint64_t args[] = {v[0], v[1], bits}, out[4] = {};
  return hornCall(0x20040CD6E8318D64ULL, args, 3, out);
}
static void hornRestore(void) {
  if (hornState.vehicle[0] && hornSet(hornState.vehicle, hornState.capacity))
    memset(&hornState, 0, sizeof hornState);
}
static void hornTick(void) {
  bool driving = !menu && !phone && !onMap() && !settingsStart &&
                 (mapContext & (1u << VEHACCEL));
  bool boost = driving && hornDown(BOOSTKEY);
  if (boost && hornDown(FORWARD))
    control("INPUT_VEH_CAR_BOOST", 1.f);
  // A held nitrous binding can outlive the throttle edge in RICO.
  if (boost && !hornDown(FORWARD) && !hornDown(HORNKEY)) {
    uint64_t args[] = {0, action_id("INPUT_VEH_HORN"), 1}, out[4] = {};
    hornCall(0xF863094301664992ULL, args, 3, out);
  }
  bool requestedHorn =
      driving && !boost && hornDown(HORNKEY) && hornDown(FORWARD);
  uint64_t v[4] = {};
  if (!requestedHorn || !hornTarget(v)) {
    if (hornState.vehicle[0] &&
        (!driving || boost || requestedHorn || ++hornState.release >= 3))
      hornRestore();
    return;
  }
  if (!hornState.vehicle[0]) {
    uint32_t bits;
    if (!hornCapacity(v, &bits) || !hornSet(v, 0)) {
      static bool warned;
      if (!warned)
        diag("Native Input: horn capacity unavailable\n");
      warned = true;
      return;
    }
    memcpy(hornState.vehicle, v, 16);
    hornState.capacity = bits;
  }
  hornState.release = 0;
  control("INPUT_VEH_HORN", 1.f);
}
