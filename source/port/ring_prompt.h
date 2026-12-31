// RICO's live icon requests are made every frame by RicoLive.tick.
// Keep its wrapper alive so the stock picture returns when hotwiring ends.
// Only the child class changes. Never edit the game's strings or icon files.
static atomic_long galleryIconAt;
static atomic_uint vehicleGalleryCap;
static bool gymPicture(const char *s, size_t n) {
  const char suffix[] = "input_icons::Main_Button_";
  if (!workoutScreen || weightMode || gymMode != 0 || !treadmillEnabled || menu || phone || n < sizeof suffix + 8 || memcmp(s, "rico:", 5) ||
      memcmp(s + n - 4 - (sizeof suffix - 1), suffix, sizeof suffix - 1))
    return false;
  // Door PIN entry briefly shows a button also used by the gym.
  // Wait for actual dial evidence in this shared minigame context.
  if (pinCandidate && !cardioCap && !recentDial()) return false;
  unsigned id = 0;
  for (size_t i = n - 4; i < n; i++) {
    if (s[i] < '0' || s[i] > '9')
      return false;
    id = id * 10 + s[i] - '0';
  }
  unsigned cap = cardioCap;
  if (id != 1127 && id != 1032 && id != 1030 && id != (cap ? 1000 + cap : 1126))
    return false;
  // The live prompt defines the dial lifetime. Samples only measure fill.
  dialSeen = milliseconds();
  return true;
}
static bool ringPicture(const char *s, size_t n) {
  static const char suffix[] = "input_icons::Main_Button_";
  const size_t m = sizeof suffix - 1;
  if (n < 5 + m + 4 || memcmp(s, "rico:", 5))
    return false;
  const char *name = s + n - 4 - m;
  if ((name != s + 5 && name[-1] != '.') || memcmp(name, suffix, m))
    return false;
  unsigned id = 0;
  for (size_t i = n - 4; i < n; i++) {
    if (s[i] < '0' || s[i] > '9')
      return false;
    id = id * 10 + s[i] - '0';
  }
  // LIVE_BASE + left stick pictures or KEY_CAP_BASE + W.
  return (id >= 1012 && id <= 1015) || (id >= 1017 && id <= 1020) ||
         id == 1058 || id == 1144;
}
typedef uintptr_t(__attribute__((ms_abi)) * Definition)(uintptr_t, uintptr_t,
                                                        uintptr_t, uintptr_t,
                                                        uintptr_t, uintptr_t);
static uintptr_t originalDefinition;
static atomic_uint panelSource, panelCap;
static atomic_bool seatedPhoneIcon, tvTrigger;
static atomic_uint localsCap, doorCap, interactionSource=109;
// The live RT wrapper, the assigned key wrapper and its cached drawing
// all resolve to the same click artwork. Only rewrite during a live prompt.
static bool doorPicture(const char *name,size_t n) {
  static const char prefix[]="input_icons::Main_Button_";
  if (n<5+sizeof prefix-1+3 || memcmp(name,"rico:",5)) return false;
  const char *tail=strstr(name+5,prefix);
  if (!tail || (tail!=name+5 && tail[-1]!='.')) return false;
  const char *digits=tail+sizeof prefix-1;
  unsigned id=0;
  if (name+n-digits<3 || name+n-digits>4) return false;
  for (const char *c=digits;c<name+n;c++) {
    if (*c<'0'||*c>'9') return false;
    id=10*id+(*c-'0');
  }
  return id==1000+interactionSource || id==700+interactionSource ||
         (interactionSource==109 && id==1037);
}
typedef struct {
  uint32_t type;
  uint32_t reserved[3];
  uintptr_t node;
} IconValue;
typedef struct {
  uintptr_t text;
  uint64_t reserved[2];
  uint32_t refs, flags, length, padding;
} IconString;
static uintptr_t __attribute__((ms_abi))
ringDefinition(uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d, uintptr_t e,
               uintptr_t arg) {
  Definition next = (Definition)originalDefinition;
  bool lifting = gymMode == 0 && !menu && !phone && (gymActive || workoutScreen);
  unsigned cap = panelCap ? 0 : doorCap;
  unsigned local = localsCap;
  bool seatedCandidate=seatedPhoneIcon && !menu && !phone && !local;
  // The standing TV builds its icons on the trigger edge, before the
  // Watch/Turn Off prompt list is available. Leave the phone binding alone.
  bool tvCandidate=tvTrigger && !menu && !phone && !hot && !cardio && !lifting;
  if (arg && (!menu || hot || cardio || lifting || cap || local || panelCap || seatedCandidate || tvCandidate)) {
    IconValue value;
    IconString node;
    char name[256];
    if (read_title(arg, (uint8_t *)&value, sizeof value) && value.node &&
        read_title(value.node, (uint8_t *)&node, sizeof node) && node.text &&
        node.length >= 30 && node.length < sizeof name &&
        read_title(node.text, (uint8_t *)name, node.length)) {
      name[node.length] = 0;
      if (!menu && !phone && !strncmp(name,"rico:",5) &&
          strstr(name,"input_icons::Main_Button_1129") && !strcmp(name+node.length-4,"1129"))
        galleryIconAt=milliseconds();
      bool wasd = hot && ringPicture(name, node.length);
      bool dial = !wasd && gymPicture(name, node.length);
      // Live trigger requests start RICO's typing test. Resolve the cap
      // directly during lifts, before PengVIn sees a live trigger request.
      const char *suffix = name + node.length - 4;
      bool weight = lifting && !hot && !meterVisible() &&
          !strncmp(name, "rico:", 5) && strstr(name,"input_icons::Main_Button_") &&
          (!strcmp(suffix,"1035") || !strcmp(suffix,"1037") ||
           !strcmp(suffix,"1109") || !strcmp(suffix,"1110")) &&
          (gymActive || equipment());
      bool door = cap && !hot && !cardio && !lifting && !menu && !phone &&
                  doorPicture(name,node.length);
      if (seatedCandidate && (!strcmp(name,"rico:input_icons::Main_Button_1116") ||
          !strcmp(name,"rico:input_icons::Main_Button_816"))) {
        local=120; // WheelUp for the seated Phone prompt only.
      }
      bool locals = local && !hot && !cardio && !lifting && !menu && !phone &&
                    !strncmp(name,"rico:",5) &&
                    (strstr(name,"input_icons::Main_Button_1116") ||
                     strstr(name,"input_icons::Main_Button_816"));
      unsigned target=panelCap, source=panelSource;
      unsigned icon=0;
      bool selector=target && source && !menu && !phone && !hot && !cardio &&
          sscanf(name,"rico:input_icons::Main_Button_%u",&icon)==1 &&
          (icon==1000+source || icon==700+source);
      // The live child may still be the title's D-pad Up (picture 4)
      // before RICO resolves it to the first active keyboard binding.
      unsigned galleryCap=vehicleGalleryCap;
      bool galleryCandidate=galleryCap && !menu && !phone && !hot && !lifting &&
                            !cardio && !tvCandidate && !local && !panelCap;
      const char *tvClass=(tvCandidate || galleryCandidate) && !strncmp(name,"rico:",5)
          ? strstr(name+5,"input_icons::Main_Button_") : NULL;
      bool volumeUp=false, galleryUp=false;
      if(tvClass && (tvClass==name+5 || tvClass[-1]=='.')) {
        const char *number=strrchr(tvClass,'_')+1;
        galleryUp=galleryCandidate && !strcmp(number,"1004");
        volumeUp=tvCandidate && (!strcmp(number,"1004") || !strcmp(number,"1120") || !strcmp(number,"820"));
#if defined(NI_DEBUG) && defined(NI_ICON_LOG)
        static atomic_bool logged[1200];
        unsigned picture=0;
        if(sscanf(number,"%u",&picture)==1 && picture<1200 &&
           !atomic_exchange(&logged[picture],true))
          diag("icon request=%s volume_up=%d vehicle_gallery=%d\n",name,volumeUp,galleryUp);
#endif
      }
      if (!wasd && !dial && !weight && !door && !locals && !selector && !volumeUp && !galleryUp)
        return next(a,b,c,d,e,arg);
      // RICO's 1000+ wrappers use rico:package::class. Its static art
      // (700 + 100 + token index) uses the ordinary dotted class name.
      char *split = strstr(name + 5, "::");
      if (!split) return next(a,b,c,d,e,arg);
      if (galleryUp) {
        snprintf(strrchr(name,'_')+1,4,"%u",700+galleryCap);
      } else if (volumeUp) {
        memcpy(strrchr(name,'_')+1,"816",4); // ArrowUp
      } else if (selector) {
        snprintf(strrchr(name,'_')+1,4,"%u",700+target);
      } else if (locals) {
        snprintf(strrchr(name,'_')+1,4,"%u",700+local);
      } else if (door) {
        char *digits=strrchr(name,'_')+1;
        snprintf(digits,4,"%u",700+cap);
#if defined(NI_DEBUG) && defined(NI_ICON_LOG)
        static atomic_uint lastCap;
        if (atomic_exchange(&lastCap,cap)!=cap)
          diag("audit icon source=%u replacement=%u\n",(unsigned)interactionSource,cap);
#endif
      }
      else
        memcpy(name + node.length - 4, wasd ? "815" : dial ? "814" : "810", 4);
      *split = '.';
      memmove(split + 1, split + 2, strlen(split + 2) + 1);
      // Hide the fixed drawing only once the movable copy is rendering.
      node.text = (uintptr_t)(dial && movingIcon ? "flash.display.Sprite" : name + 5);
      node.length = strlen((const char *)node.text);
      node.refs = 1;
      value.node = (uintptr_t)&node;
      return next(a, b, c, d, e, (uintptr_t)&value);
    }
  }
  return next(a, b, c, d, e, arg);
}
static bool installRingPrompt(void) {
  static const uint8_t head[] = {0x56, 0x48, 0x83, 0xec, 0x30, 0x48, 0x8b,
                                 0x4c, 0x24, 0x68, 0x4c, 0x89, 0xc8, 0x44,
                                 0x8b, 0x09, 0x48, 0x8b, 0x71, 0x10};
  static const uint8_t lookup[] = {
      0x44, 0x8b, 0x46, 0x20, 0x4c, 0x8b, 0x0e, 0x48, 0x8b, 0x89,
      0x98, 0,    0,    0,    0x44, 0x89, 0x44, 0x24, 0x20, 0x49,
      0x89, 0xc0, 0xe8, 0x39, 0,    0,    0,    0xff, 0x4e, 0x18};
  uint8_t bytes[sizeof lookup];
  uintptr_t target = api.title_base + 0x58f2af0;
  if (!api.title_base || api.title_image_size < 0x58f2b90 || !api.memory.read ||
      !api.detours.install || !api.detours.remove ||
      !read_title(target, bytes, sizeof head) ||
      memcmp(bytes, head, sizeof head) ||
      !read_title(target + 0x4c, bytes, sizeof lookup) ||
      memcmp(bytes, lookup, sizeof lookup))
    return false;
  pengvin_detour_desc_t desc = {sizeof desc,
                                0,
                                target,
                                head,
                                sizeof head,
                                (uintptr_t)ringDefinition,
                                &originalDefinition};
  unsigned err =
      api.detours.install(api.detours.ctx, &desc, &handles[installed]);
  if (err)
    return false;
  installed++;
  return true;
}
