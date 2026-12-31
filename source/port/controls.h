// Native bindings must stay synchronized with the startup RICO profile.
enum Shortcut {
  PANEL,
  USEPHONE,
  PHONEBACK,
  STEER,
  GRIP,
  PUSH,
  LIFT,
  LEFTKEY,
  RIGHTKEY,
  MAP_CONFIRM,
  LOCUP,
  LOCDOWN,
  LOCOPEN,
  LOCCLOSE,
  MAPEXIT,
  RECENTER,
  FORWARD,
  BACK,
  OPENMAP,
  VEHSETTINGS,
  RADIOUP,
  RADIODOWN,
  RADIOPREV,
  RADIONEXT,
  STATIONPREV,
  FOOTMENU,
  SCOPEKEY,
  AIMKEY,
  HORNKEY, BOOSTKEY, DIGITKEY, INTERACTKEY, USEITEM, PAUSEKEY, FRONTSELECT, TAKEBEER, BIKEFAST, POVKEY, FOCUSKEY, SIGNALLEFT, INSPECTKEY, PROVOKE, LOCKON_NEG, THROWKEY, BREAKKEY, FIREKEY, GALLERYKEY, WHEELIE, MOTOLEAN, CAMIN, CAMOUT, FILTERNEXT, FILTERPREV, CARAIM, INSPECTHOLD, PHONEUP, PHONERIGHT, PHONEDOWN, PHONELEFT, PHONEACCEPT,
  HOLSTERKEY, QUICKITEMKEY, GREETKEY, LOCKON_POS, VIEWKEY, GALLERYZOOM, PANELHOLD, PANELNEXT, COVERPAD, SCROLLUPKEY, SCROLLDOWNKEY, MENUBACKKEY, MENULEFTKEY, SQUAREHOME, MENUOPTIONKEY, CARDOORKEY, BAGDROPKEY, NSHORT
};
static atomic_bool profileReady, assignedKey[256], suppressedKey[256];
static atomic_bool binds[NSHORT][256];
static atomic_int primary[NSHORT];
static unsigned char relay[256];
static atomic_bool forwarded[256], keyGrip, keySteer;
static int vk(const char *s) {
  if (!*s)
    return 0;
  if (!strcmp(s, "Esc"))
    return 27;
  for (int i = 1; i < 256; i++)
    if (!strcmp(label(i), s))
      return i;
  if (*s == 'F' && atoi(s + 1) > 0 && atoi(s + 1) <= 12)
    return 111 + atoi(s + 1);
  if (!strncmp(s, "Numpad", 6))
    return 96 + atoi(s + 6);
  const char *buttons[] = {"LeftClick", "RightClick", "MiddleClick", "Mouse4",
                           "Mouse5",    "WheelUp",    "WheelDown"};
  for (int i = 0; i < 7; i++)
    if (!strcmp(s, buttons[i]))
      return 124 + i;
  return 0;
}
static void captureBindings(bool live) {
  bool used[256]={0};
  for (int i=1;i<=count;i++)
    for (int j=0;j<keyCount[i];j++) {
      int k=vk(keys[i][j]);
      if (k>0 && k<256) used[k]=true;
    }
  // Preserve host-only assignments not displayed by the editor.
  for(int r=0;r<savedRows;r++) if(!owner[r] && rows[r][0]!='#') {
    const char *part=strstr(rows[r]," = ");
    if (!part) continue;
    for(part+=3;part;) {
      char token[32]={0};
      if(sscanf(part," %31[^ ,^@!#]",token)==1) {
        int k=vk(token);
        if(k>0 && k<256) used[k]=true;
      }
      part=strchr(part,',');
      if(part) part++;
    }
  }
  for(int k=1;k<256;k++) assignedKey[k]=used[k];
  profileReady=safe && count>0;
  const char *ids[] = {"JF_PANEL",
                       "INPUT_PHONE",
                       "JF_PHONE_BACK",
                       "JF_STEER",
                       "JF_GRIP",
                       "JF_PUSH",
                       "INPUT_SCRIPT_RDOWN",
                       "MOVE_LEFT",
                       "MOVE_RIGHT",
                       "INPUT_MAP_MENU_ACCEPT",
                       "JF_MAP_UP",
                       "JF_MAP_DOWN",
                       "INPUT_MAP_MENU_RIGHT",
                       "0xb28245d7",
                       "INPUT_MAP_MENU_CANCEL",
                       "INPUT_MAP_MENU_LS",
                       "MOVE_FORWARD",
                       "MOVE_BACK",
                       "INPUT_MAP",
                       "INPUT_VEH_OPEN_VEHICLE_MENU",
                       "0x69cf4b1f",
                       "0x7e8db55c",
                       "0xb8cf12de",
                       "INPUT_HUD_QUICK_SELECT_AUDIO_SELECTION_NEXT",
                       "INPUT_HUD_QUICK_SELECT_AUDIO_SELECTION_PREV",
                       "INPUT_PLAYER_MENU",
                       "INPUT_TOGGLE_WEAPON_SCOPE",
                       "PAD_L2", "INPUT_VEH_HORN", "INPUT_VEH_CAR_BOOST",
                       "INPUT_MINIGAME_ACTION", "INPUT_CONTEXT", "0x7e29e406",
                       "INPUT_FRONTEND_PAUSE", "INPUT_FRONTEND_ACCEPT",
                       "JF_TAKE_BEER", "INPUT_VEH_PUSHBIKE_SPRINT", "INPUT_SWITCH_CAMERA", "INPUT_SPECIAL_ABILITY_ACTION", "INPUT_VEH_INDICATOR_LEFT", "0x465e9946",
                       "INPUT_INTERACT_NEG", "INPUT_INTERACT_LOCKON_NEG",
                       "JF_THROW", "JF_BREAK_OPEN", "PAD_R2", "JF_GALLERY", "JF_WHEELIE", "JF_MOTO_LEAN", "JF_CAMERA_IN", "JF_CAMERA_OUT", "JF_FILTER_NEXT", "JF_FILTER_PREV", "INPUT_VEH_CAR_AIM", "INPUT_ITEM_INSPECT_ZOOM", "JF_PHONE_NAV_UP", "PAD_DPAD_RIGHT", "INPUT_FRONTEND_NAV_DOWN", "PAD_DPAD_LEFT", "JF_PHONE_ACCEPT", "INPUT_TOGGLE_HOLSTER", "INPUT_QUICK_EQUIP_ITEM", "INPUT_INTERACT_POS", "INPUT_INTERACT_LOCKON_POS", "PAD_VIEW", "JF_GALLERY_ZOOM", "INPUT_SHOW_SWITCH_CHARACTER", "INPUT_SWITCH_CHARACTER", "PAD_R1", "INPUT_GAME_MENU_SCROLL_BACKWARD", "INPUT_GAME_MENU_SCROLL_FORWARD", "INPUT_FRONTEND_CANCEL", "INPUT_GAME_MENU_LEFT", "PAD_SQUARE", "INPUT_GAME_MENU_OPTION", "INPUT_ENTER", "INPUT_DROP"};
  for (int i = 0; i < NSHORT; i++) {
    if (live && i<PANELHOLD && strncmp(ids[i], "JF_", 3))
      continue;
    primary[i] = 0;
    for (int k = 0; k < 256; k++)
      binds[i][k] = false;
  }
  if (!live)
    memset(relay, 0, sizeof relay);
  for (int r = 0; r < savedRows; r++) {
    if (rows[r][0] == '#')
      continue;
    for (int i = 0; i < NSHORT; i++)
      if ((!live || i>=PANELHOLD || !strncmp(ids[i],"JF_",3)) && isid(rows[r], ids[i]))
        for (int j = 0; j < keyCount[owner[r]]; j++) {
          int k = vk(keys[owner[r]][j]);
          if (k) {
            if (!primary[i])
              primary[i] = k;
            binds[i][k] = true;
          }
        }
    const char *alt = strstr(rows[r], " # alt, ");
    if (!live && alt && !isid(rows[r], "0xb8cf12de")) {
      char code[32] = {0};
      sscanf(strstr(rows[r], " = ") + 3, "%31[^ ^!,@]", code);
      int k = vk(alt + 8);
      if (k)
        relay[k] = vk(code);
    }
  }
}
static void snapshot(void) { captureBindings(false); }
static void liveShortcuts(void) {
  captureBindings(true);
  keySteer = keyGrip = steering = grip = false;
}
static int firstBind(int i) {
  for (int k = 1; k < 256; k++)
    if (binds[i][k])
      return k;
  return 0;
}
static bool forwardAlt(unsigned k, bool down) {
  if (!relay[k])
    return false;
  if (forwarded[k] != down &&
      api.input_ext.inject_key(api.input_ext.ctx, relay[k], down))
    forwarded[k] = down;
  return true;
}
static unsigned buttonMask(int i) {
  unsigned mask = 0;
  for (int j = 0; j < 5; j++)
    if (binds[i][124 + j])
      mask |= 1 << j;
  return mask;
}

// Optional interface with the matching RICO build. Mouse and script callbacks
// exchange atomic snapshots, never title pointers.
uint32_t jf_input_v7(uint32_t flags) {
  hostGym = flags & 1;
  hostMap = flags & 2;
  if (!hostMap)
    legend = false;
  return 0x80000000u | ((unsigned)primary[GRIP] << 16) |
         (gymActive ? gymDepth : 0);
}
static atomic_uchar locationHeld[256];
static bool mapKey(unsigned k, bool down) {
  if (!down && locationHeld[k]) {
    int out = atomic_exchange(&locationHeld[k], 0);
    api.input_ext.inject_key(api.input_ext.ctx, out, false);
    return true;
  }
  if (down && locationHeld[k])
    return true;
  if (!hostMap && !onMap())
    return false;
  if (down) {
    if (binds[LOCOPEN][k] || binds[LOCCLOSE][k] || binds[LOCUP][k] ||
        binds[LOCDOWN][k] || binds[RECENTER][k] || (k >= 37 && k <= 40))
      requestMapCenter();
    if (legend && binds[LOCCLOSE][k] && !binds[MAPEXIT][k]) {
      // RICO clears LEGEND_OPEN before evaluating conditional Left.
      // Send the configured map cancel only for the list, preserving Esc.
      int cancel = primary[MAPEXIT];
      if (cancel && cancel != k && api.input_ext.inject_key &&
          api.input_ext.inject_key(api.input_ext.ctx, cancel, true)) {
        locationHeld[k] = cancel;
        legend = false;
        return true;
      }
    }
    if (binds[LOCOPEN][k])
      legend = true;
    if (binds[LOCCLOSE][k] || binds[MAPEXIT][k])
      legend = false;
    if (binds[RECENTER][k] || binds[FORWARD][k] || binds[BACK][k] ||
        binds[LEFTKEY][k] || binds[RIGHTKEY][k] || legend)
      followCursor = false;
  }
  if (legend) {
    unsigned out = binds[LOCUP][k] ? 38 : binds[LOCDOWN][k] ? 40 : 0;
    if (out && out != k) {
      if (down && !locationHeld[k] &&
          api.input_ext.inject_key(api.input_ext.ctx, out, true))
        locationHeld[k] = out;
      return true;
    }
    if (!out && (k == 38 || k == 40))
      return true;
  }
  return false;
}
