// Keep the editable profile separate from the packaged defaults.
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static char path[4096], rows[800][512], names[800][128], query[40], info[128];
static int savedRows;
static char startup[800][512], nextRows[800][512];
static void liveShortcuts(void);
static const char *body(const char *s);
static bool restartNeeded(void) {
  for (int r = 0; r < savedRows; r++)
    if (strncmp(body(startup[r]), "JF_", 3) && strcmp(startup[r], rows[r]))
      return true;
  return false;
}
static int count, list[800], size, offset, sel, tab, category, px = 720,
                                                               py = 380;
static bool edit, searching;
static char selected[48];
static struct hit {
  int x, y, w, h;
  char key[32];
} hits[128];
static int nhits;
static void hit(int x, int y, int w, int h, const char *k) {
  if (nhits >= 128)
    return;
  struct hit *b = &hits[nhits++];
  b->x = x;
  b->y = y;
  b->w = w;
  b->h = h;
  snprintf(b->key, sizeof b->key, "%s", k);
}
#include "catalog.h"
#define LEN(a) (int)(sizeof(a) / sizeof((a)[0]))
static const char *cats[] = {"All",      "General",   "On foot",
                             "Combat",   "Vehicles",  "Car / Bike / Boat",
                             "Aircraft", "Parachute", "Phone",
                             "LAB"};
static const char *heads[] = {
    "",         "GENERAL",         "ON FOOT",
    "COMBAT",   "VEHICLE GENERAL", "CARS / BIKES / BOATS",
    "AIRCRAFT", "PARACHUTE",       "CELLPHONE",
    "LAB"};
static int owner[800], section[800], num[800], keyCount[800], def[800], slot,
    first;
static bool advanced, extra[800], changed[800], safe = true;
static char keys[800][16][32];
static int detail[2600], total, rowY[800], extent;
static int clamp(int v, int hi) {
  return v < 0 || hi < 0 ? 0 : v > hi ? hi : v;
}
static bool contains(const char *s, const char *q) {
  for (; *s; s++)
    if (!strncasecmp(s, q, strlen(q)))
      return true;
  return !*q;
}
static const char *body(const char *s) {
  return !strncmp(s, "# JF off ", 9) ? s + 9 : s;
}
static bool isid(const char *s, const char *id) {
  s = body(s);
  size_t n = strlen(id);
  return !strncmp(s, id, n) && !strncmp(s + n, " = ", 3);
}
static bool uses(int i, const char *k) {
  for (int j = 0; j < keyCount[i]; j++)
    if (!strcmp(keys[i][j], k))
      return true;
  return false;
}
static void refresh(void) {
  memset(keyCount, 0, sizeof keyCount);
  memset(changed, 0, sizeof changed);
  memset(keys, 0, sizeof keys);
  for (int r = 0; r < savedRows; r++) {
    int i = owner[r];
    if (!i)
      continue;
    if (def[r] >= 0 && strcmp(rows[r], defaults[def[r]]))
      changed[i] = true;
    if (rows[r][0] == '#')
      continue;
    const char *p = strstr(rows[r], " = ");
    if (!p)
      continue;
    p += 3;
    while (p && *p) {
      while (*p == ' ')
        p++;
      char k[32];
      snprintf(k, sizeof k, "%.*s", (int)strcspn(p, " ,^@!#"), p);
      if (*k && !uses(i, k) && keyCount[i] < 16)
        strcpy(keys[i][keyCount[i]++], k);
      p = strchr(p, ',');
      if (p)
        p++;
    }
  }
}
static bool visible(int i) { return !extra[i] || advanced || *query; }
static void inspect(const char *k) {
  char tmp[48];
  snprintf(tmp, sizeof tmp, "%s", k);
  strcpy(selected, tmp);
  total = first = 0;
  int last = 0, picked = 0;
  for (int i = 1; i <= count; i++)
    if (visible(i) && uses(i, k)) {
      if (section[i] != last) {
        if (total % 11 == 10)
          detail[total++] = 0;
        last = section[i];
        detail[total++] = -last;
      }
      if (i == sel)
        picked = total;
      detail[total++] = i;
    }
  first = picked / 22 * 22;
}
static void filter(void) {
  int last = 0;
  size = offset = extent = 0;
  for (int i = 1; i <= count; i++) {
    if (!visible(i) || (category && section[i] != category))
      continue;
    bool yes = contains(names[i], query);
    if (!strncmp(names[i], "Equip hat", 9))
      yes |= contains("put on headwear clothing accessories items", query);
    if (!strcmp(names[i], "Context action / Interact"))
      yes |= contains("boot storage open car trunk", query);
    if (!yes && *query)
      for (int r = 0; r < savedRows; r++)
        if (owner[r] == i) {
          const char *line = body(rows[r]);
          char id[128];
          snprintf(id, sizeof id, "%.*s", (int)strcspn(line, " "), line);
          if (contains(id, query)) {
            yes = true;
            break;
          }
        }
    if (!yes)
      continue;
    if (last != section[i]) {
      last = section[i];
      extent += 34;
    }
    rowY[i] = extent;
    extent += 38;
    list[size++] = i;
  }
  sel = size ? list[0] : 0;
  slot = 0;
  inspect(keys[sel][0]);
}
// INPUT_CONTEXT owns the primary prompt family. Older slots and imports
// can carry stale secondary keys on individual rows. Leave other groups alone.
static bool syncFamily(char data[][512],const char *id,const char *name,int sectionId) {
  const char *master=NULL;
  for(int r=0;r<savedRows;r++) if(isid(data[r],id)) {
    if(master) return false; // Do not flatten a multi-line conditional profile.
    master=data[r];
  }
  if(!master) return false;
  const char *rhs=strstr(body(master)," = ");
  const char *prefix=master[0]=='#' ? "# JF off " : "";
  bool changedAny=false;
  for(int j=0;j<LEN(catalog);j++) {
    const struct definition *d=catalog+j;
    if(d->section!=sectionId || d->extra || strcmp(d->name,name) ||
       !strcmp(d->id,id)) continue;
    for(int r=0;r<savedRows;r++) if(isid(data[r],d->id)) {
      char line[512];
      int n=snprintf(line,sizeof line,"%s%s%s",prefix,d->id,rhs);
      if(n>0 && n<(int)sizeof line && strcmp(data[r],line)) {
        strcpy(data[r],line);
        changedAny=true;
      }
    }
  }
  return changedAny;
}
static bool syncInteract(char data[][512]) {
  bool changed=syncFamily(data,"INPUT_CONTEXT","Context action / Interact",1);
  return syncFamily(data,"INPUT_DROP","Drop carried item",2) || changed;
}
static const char *trailerRows[]={"0x5d1bfa76"};
static bool syncTrailer(char data[][512]) {
  const char *assignment=NULL;
  for (int r=0;r<savedRows;r++)
    if (isid(data[r],"INPUT_VEH_TOGGLE_HOOK_ATTACH") && data[r][0]!='#')
      assignment=strchr(data[r],'=');
  if (!assignment || strlen(assignment)>495) return false;
  bool updated=false;
  for (int r=0;r<savedRows;r++) for (int i=0;i<LEN(trailerRows);i++)
    if (isid(data[r],trailerRows[i]) && data[r][0]!='#' &&
        !strcmp(strchr(data[r],'='),"= Home") && strcmp(assignment,"= Home")) {
      snprintf(data[r],512,"%s %s",trailerRows[i],assignment);
      updated=true;
    }
  return updated;
}
static bool retiredControl(const char *line) {
  return isid(line, "INPUT_ACCURATE_AIM") || isid(line, "INPUT_DROP_WEAPON") || isid(line, "INPUT_DROP_AMMO") ||
         isid(line, "0xac4bd4f1") || isid(line, "0xC294BF44") ||
         isid(line, "0x16B3B441");
}
static bool commit(char next[][512]);
// RICO switches the horn action to nitrous under throttle. Keep the
// generated conditional clauses out of F2's editable horn and boost lists.
static void decodeHorn(char *line) {
  if (strncmp(line, "INPUT_VEH_HORN = ", 17) || !strstr(line, "RICO_NITROUS"))
    return;
  char out[512] = "INPUT_VEH_HORN = ";
  char *rest = line + 17, *part;
  while ((part = strsep(&rest, ","))) {
    while (*part == ' ') part++;
    if (strstr(part, " if RICO_NITROUS")) continue;
    char *end = strstr(part, " unless RICO_NITROUS");
    if (end) *end = 0;
    if (strlen(out) + strlen(part) + 2 >= sizeof out) return;
    if (strlen(out) > 17) strcat(out, ", ");
    strcat(out, part);
  }
  if (strlen(out) > 17) strcpy(line, out);
}
static bool encodeHorn(char out[512], const char *horn, const char *boost) {
  strcpy(out, "INPUT_VEH_HORN = ");
  for (int i = 0; i < 2; i++) {
    const char *row = i ? boost : horn;
    if (!row || *row == '#') continue;
    const char *key = strstr(row, " = ") + 3;
    while (*key) {
      size_t len = strcspn(key, " ,^@!#");
      if (!len || strlen(out) + len + 25 >= 512) return false;
      if (strlen(out) > 17) strcat(out, ", ");
      strncat(out, key, len);
      strcat(out, i ? " if RICO_NITROUS" : " unless RICO_NITROUS");
      key = strchr(key, ',');
      if (!key) break;
      while (*++key == ' ') {}
    }
  }
  return true;
}
// RICO reads its own file before loading mods. Detect the common case
// where the editor and the running game are pointed at different profiles.
static bool profileMismatch(void) {
  const char *override = getenv("NATIVE_INPUT_PROFILE");
  if (override) return strcmp(override, path) != 0;
  char file[4096], line[8192];
  if (!getenv("HOME")) return false;
  snprintf(file, sizeof file, "%s/.config/PengVIn/config.toml", getenv("HOME"));
  FILE *f = fopen(file, "r");
  if (!f) return false;
  bool input = false, mismatch = true;
  while (fgets(line, sizeof line, f)) {
    char *s = line + strspn(line, " \t");
    if (*s == '[') input = !strncmp(s, "[input]", 7);
    if (input && !strncmp(s, "key_binds", 9)) {
      char *eq = strchr(s, '=');
      if (!eq) continue;
      char *v = eq + 1 + strspn(eq + 1, " \t");
      if (*v != '"' && *v != 39) continue;
      char *end = strchr(v+1, *v);
      if (end) {
        *end = 0;
        mismatch = strcmp(v+1, path) != 0;
      }
    }
  }
  fclose(f);
  return mismatch;
}
static const struct { const char *id, *line; } additions[] = {
  {"JF_PHONE_BACK", "JF_PHONE_BACK = Esc, RightClick"},
  {"JF_TAKE_BEER", "JF_TAKE_BEER = F"},
  {"JF_THROW", "JF_THROW = LeftClick"},
  {"JF_BREAK_OPEN", "JF_BREAK_OPEN = G"},
  {"JF_GALLERY", "JF_GALLERY = H"},
  {"JF_WHEELIE", "JF_WHEELIE = Ctrl"},
  {"JF_MOTO_LEAN", "JF_MOTO_LEAN = Shift"},
  {"JF_CAMERA_IN", "JF_CAMERA_IN = ArrowUp"},
  {"JF_CAMERA_OUT", "JF_CAMERA_OUT = ArrowDown"},
  {"JF_FILTER_NEXT", "JF_FILTER_NEXT = WheelUp"},
  {"JF_FILTER_PREV", "JF_FILTER_PREV = WheelDown"},
  {"JF_PHONE_NAV_UP", "JF_PHONE_NAV_UP = ArrowUp"},
  {"JF_PHONE_ACCEPT", "JF_PHONE_ACCEPT = Enter"},
  {"JF_GALLERY_ZOOM", "JF_GALLERY_ZOOM = LeftClick"},
  {NULL, NULL}
};
static bool optionalRow(int r) {
  for (int i=0; additions[i].id; i++)
    if (isid(rows[r], additions[i].id)) return true;
  return false;
}
static bool optionalDefault(int r) {
  if (!strcmp(rows[r],"# JF off INPUT_SPECIAL_ABILITY = Unbound") ||
      !strcmp(rows[r],"# JF off INPUT_SPECIAL_ABILITY_EXIT = Unbound")) return true;
  for (int i=0; additions[i].id; i++)
    if (!strcmp(rows[r], additions[i].line)) return true;
  return false;
}
static void syncFocus(char next[][512]);
static void loadprofile(void) {
  if (!getenv("HOME"))
    return;
  snprintf(path, sizeof path, "%s/.config/PengVIn/native-input/jf-touch.txt",
           getenv("HOME"));
  FILE *f = fopen(path, "r");
  if (!f) {
    // Accept a manually copied keys.txt too. Do not rename or overwrite it.
    snprintf(path, sizeof path, "%s/.config/PengVIn/native-input/keys.txt",
             getenv("HOME"));
    f = fopen(path, "r");
    if (!f) {
      strcpy(info, "Copy keys.txt as native-input/jf-touch.txt and select it in PengVIn.");
      return;
    }
  }
  while (savedRows < 780 && fgets(rows[savedRows], 512, f)) {
    char *r = rows[savedRows++];
    if (!strchr(r, '\n') && !feof(f))
      safe = false;
    r[strcspn(r, "\r\n")] = 0;
    if (!strncmp(r, "# JF_", 5))
      memmove(r, r + 2, strlen(r + 2) + 1);
  }
  if (!feof(f) || ferror(f))
    safe = false;
  fclose(f);
  for (int r = 0; r < savedRows; r++) decodeHorn(rows[r]);
  // Older 2.0 profiles end before the phone shortcut. Materialize it
  // on the next save without renumbering any existing slot records.
  bool hasBack = false;
  for (int i=0; savedRows && safe && additions[i].id; i++) {
    bool found = false;
    for (int r=0; r<savedRows; r++) found |= isid(rows[r], additions[i].id);
    if (!strcmp(additions[i].id,"JF_PHONE_BACK")) hasBack = found;
    if (!found) strcpy(rows[savedRows++], additions[i].line);
  }
  // Exports omit the two hidden focus rows. Append so existing slot
  // numbering stays stable if an export was installed as a raw key file.
  bool hasAction=false, hasToggle=false, hasExit=false;
  for(int r=0;r<savedRows;r++) {
    hasAction |= isid(rows[r],"INPUT_SPECIAL_ABILITY_ACTION");
    hasToggle |= isid(rows[r],"INPUT_SPECIAL_ABILITY");
    hasExit |= isid(rows[r],"INPUT_SPECIAL_ABILITY_EXIT");
  }
  bool missingFocus=hasAction && (!hasToggle || !hasExit);
  if (missingFocus && safe) {
    if(!hasToggle) strcpy(rows[savedRows++],"# JF off INPUT_SPECIAL_ABILITY = Unbound");
    if(!hasExit) strcpy(rows[savedRows++],"# JF off INPUT_SPECIAL_ABILITY_EXIT = Unbound");
  }
  memcpy(startup, rows, sizeof rows);
  // Older 2.0 profiles have five extra records. Preserve the line numbers
  // used by local slot files while retiring the actual RICO assignments.
  if (profileMismatch()) safe = false;
  if (safe) {
    bool migrate = false;
    memcpy(nextRows, rows, sizeof rows);
    for (int r = 0; r < savedRows; r++)
      if (retiredControl(rows[r])) {
        strcpy(nextRows[r], "# Reserved for older profiles");
        migrate = true;
      }
    // In older profiles the keypad inherited the Interact key. Split
    // only the inherited default and the F layout, preserving custom keys.
    if (!hasBack) {
      for (int r = 0; r < savedRows; r++) {
        if (strcmp(rows[r], "INPUT_MINIGAME_ACTION = F") &&
            strcmp(rows[r], "INPUT_MINIGAME_ACTION = E"))
          continue;
        for (int j = 0; j < savedRows; j++) {
          if (isid(rows[j], "INPUT_CONTEXT") && rows[j][0] != '#' &&
              !strcmp(strchr(rows[r], '='), strchr(rows[j], '='))) {
            strcpy(nextRows[r], "INPUT_MINIGAME_ACTION = R");
            migrate = true;
            break;
          }
        }
      }
    }
    if (missingFocus) { syncFocus(nextRows); migrate=true; }
    migrate |= syncInteract(nextRows);
    migrate |= syncTrailer(nextRows);
    if (migrate) {
      if (commit(nextRows)) {
        memcpy(rows, nextRows, sizeof rows);
        strcpy(info, "Restart PengVIn to apply updated bindings.");
      } else
        strcpy(info, "Could not update old bindings.");
    }
  }

  memset(def, -1, sizeof def);
  for (int j = 0; j < LEN(catalog); j++) {
    const struct definition *d = catalog + j;
    int occurrence = 0;
    for (int r = 0; r < savedRows; r++)
      if (isid(rows[r], d->id)) {
        int i = 1;
        for (; i <= count; i++)
          if (section[i] == d->section && !strcmp(names[i], d->name))
            break;
        if (i > count) {
          count++;
          strcpy(names[i], d->name);
          section[i] = d->section;
          extra[i] = d->extra;
        }
        owner[r] = i;
        num[i]++;
        int n = 0;
        for (int t = 0; t < LEN(defaults); t++)
          if (isid(defaults[t], d->id) && n++ == occurrence) {
            def[r] = t;
            break;
          }
        occurrence++;
      }
  }
  refresh();
  filter();
}
static void jump(int i) {
  if (!i)
    return;
  tab = category = 0;
  query[0] = 0;
  edit = searching = false;
  *info = 0;
  if (extra[i])
    advanced = true;
  filter();
  sel = i;
  offset = clamp(rowY[i] - 152, extent - 472);
  slot = 0;
  inspect(keys[i][0]);
}
static void choose(const char *k) {
  char copy[48];
  snprintf(copy, sizeof copy, "%s", k);
  if (*query || category || tab) {
    query[0] = 0;
    category = tab = 0;
    filter();
  }
  searching = false;
  *info = 0;
  sel = 0;
  for (int i = 1; i <= count; i++)
    if (visible(i) && uses(i, copy)) {
      jump(i);
      break;
    }
  inspect(copy);
}
static bool movement(int i) {
  for (int r = 0; r < savedRows; r++)
    if (owner[r] == i && !strncmp(body(rows[r]), "MOVE_", 5))
      return true;
  return false;
}
static bool expandable(int i) { return i > 0; }
// PengVIn has single-key pad homes and a finite conditional key pool.
// Store alternates for these as comments and relay their press/release.
static bool relayRow(const char *s) {
  return !strncmp(s, "MOVE_", 5) || !strncmp(s, "PAD_", 4) ||
         !strncmp(s, "PARTIAL_", 8) || strstr(s, " if ") ||
         strstr(s, " unless ") || strchr(s, '!');
}
static bool writeProfile(const char *dest, char next[][512]);
static bool commit(char next[][512]) {
  FILE *old = fopen(path, "r");
  if (!old)
    return false;
  char line[512];
  int r = 0;
  while (fgets(line, sizeof line, old)) {
    line[strcspn(line, "\r\n")] = 0;
    if (!strncmp(line, "# JF_", 5))
      memmove(line, line + 2, strlen(line + 2) + 1);
    decodeHorn(line);
    if (r >= savedRows || strcmp(line, rows[r])) {
      fclose(old);
      return false;
    }
    r++;
  }
  while (r < savedRows && optionalDefault(r))
    r++;
  bool same = r == savedRows && !ferror(old);
  fclose(old);
  if (!same)
    return false;
  bool ok = writeProfile(path, next);
  diag("profile save success=%d\n", ok);
  return ok;
}
static bool writeProfile(const char *dest, char next[][512]) {
  int r;
  char tmp[4160];
  snprintf(tmp, sizeof tmp, "%s.XXXXXX", dest);
  int fd = mkstemp(tmp);
  if (fd < 0)
    return false;
  FILE *f = fdopen(fd, "w");
  if (!f) {
    close(fd);
    unlink(tmp);
    return false;
  }
  const char *boost = NULL;
  for (r = 0; r < savedRows; r++)
    if (isid(next[r], "INPUT_VEH_CAR_BOOST")) boost = next[r];
  for (r = 0; r < savedRows; r++) {
    const char *line = next[r];
    char routed[512];
    if (!strcmp(dest, path) && !strncmp(line, "INPUT_VEH_HORN = ", 17)) {
      if (!encodeHorn(routed, line, boost)) {
        fclose(f);
        unlink(tmp);
        return false;
      }
      line = routed;
    }
    fprintf(f, "%s%s\n", !strncmp(line, "JF_", 3) ? "# " : "", line);
  }
  bool ok = !ferror(f);
  ok = fclose(f) == 0 && ok && rename(tmp, dest) == 0;
  if (!ok)
    unlink(tmp);
  return ok;
}
static void saveBindings(char next[][512]);
static void applyBindings(char next[][512]);
enum operation { REPLACE, REMOVE, RESET, CLEAR };
static void changeBinding(enum operation op, const char *k) {
  edit = false;
  if (!sel || !safe)
    return;
  if (op == REPLACE && !*k)
    return;
  if (op == REPLACE && uses(sel, k)) {
    strcpy(info, "Already assigned here.");
    return;
  }
  char old[32];
  strcpy(old, keys[sel][slot]);
  int peer = 0, eq = 0, cy = 0;
  for (int r = 0; r < savedRows; r++) {
    if (isid(rows[r], "0xca856cec"))
      eq = owner[r];
    if (isid(rows[r], "INPUT_SELECT_NEXT_WHEEL"))
      cy = owner[r];
  }
  char desired[32] = {0};
  if (op == RESET && (sel == eq || sel == cy)) {
    for (int r = 0; r < savedRows; r++)
      if (owner[r] == sel && def[r] >= 0) {
        sscanf(strstr(defaults[def[r]], " = ") + 3, "%31[^ !,^@]", desired);
        k = desired;
        strcpy(old, keys[sel][0]);
        break;
      }
  }
  if ((op == REPLACE || op == RESET) && *old)
    peer = sel == eq ? cy : sel == cy ? eq : 0;
  char (*next)[512] = nextRows;
  memcpy(next, rows, sizeof rows);
  for (int r = 0; r < savedRows; r++)
    if (owner[r] == sel || (peer && owner[r] == peer && uses(peer, k))) {
      const char *match = owner[r] == sel ? old : k,
                 *replacement = owner[r] == sel ? k : old;
      char *line = next[r];
      const char *src = body(rows[r]);
      if (op == RESET && owner[r] == sel) {
        if (def[r] < 0) {
          strcpy(info, "No default available.");
          return;
        }
        strcpy(line, defaults[def[r]]);
        continue;
      }
      if (op == CLEAR) {
        if (strlen(src) > 499)
          return;
        strcpy(line, "# JF off ");
        strcat(line, src);
        continue;
      }
      const char *p = strstr(src, " = ") + 3;
      if (!*old && op == REPLACE) {
        if (strlen(src) + strlen(k) > 490)
          return;
        if (rows[r][0] == '#') {
          memcpy(line, src, p - src);
          strcpy(line + (p - src), k);
          const char *end = p + strcspn(p, " ,^@!#");
          strncat(line, end, strcspn(end, ",#"));
        } else {
          strcat(line, relayRow(src) ? " # alt, " : ", ");
          strcat(line, k);
          if (!relayRow(src) && strchr(p, '@'))
            strcat(line, "@");
          else if (!relayRow(src) && strchr(p, '^'))
            strcat(line, "^");
        }
        continue;
      }
      if (rows[r][0] == '#')
        continue;
      const char *begin = p;
      while (p && *p) {
        while (*p == ' ')
          p++;
        size_t len = strcspn(p, " ,^@!#");
        if (len == strlen(match) && !strncmp(p, match, len)) {
          const char *after = p + len;
          if (op == REMOVE) {
            const char *alt = strstr(begin, " # alt, ");
            if (alt && p > alt) {
              line[alt - src] = 0;
              break;
            }
            if (alt && p == begin) {
              memcpy(line, src, p - src);
              strcpy(line + (p - src), alt + 8);
              strncat(line, after, alt - after);
              break;
            }
            after += strcspn(after, ",");
            if (*after == ',') {
              after++;
              while (*after == ' ')
                after++;
            } else if (p != begin) {
              while (p > begin && p[-1] == ' ')
                p--;
              p--;
            } else {
              if (strlen(src) > 499)
                return;
              strcpy(line, "# JF off ");
              strcat(line, src);
              break;
            }
          }
          if (strlen(src) + strlen(replacement) >= 512)
            return;
          memcpy(line, src, p - src);
          strcpy(line + (p - src), replacement);
          strcat(line, after);
          break;
        }
        p = strchr(p, ',');
        if (p)
          p++;
      }
    }
  applyBindings(next);
}
// Count F2 groups, not the underlying game actions in each group.
enum { SHARE_LIMIT=5 };
static struct {
  char key[32];
  int groups;
  bool vehicle;
} bindingWarning;
static int keyUsers(const char *key) {
  int n=0;
  for(int i=1;i<=count;i++) n+=uses(i,key);
  return n;
}
static int actionGroup(const char *id) {
  for(int r=0;r<savedRows;r++) if(isid(rows[r],id)) return owner[r];
  return 0;
}
static void checkSharing(int enter,int drop,const char *added) {
  int n=keyUsers(added);
  bool pair=enter && drop && uses(enter,added) && uses(drop,added);
  if(!pair && n<SHARE_LIMIT) return;
  if(bindingWarning.vehicle || (!pair && n<=bindingWarning.groups)) return;
  snprintf(bindingWarning.key,sizeof bindingWarning.key,"%s",added);
  bindingWarning.groups=n;
  bindingWarning.vehicle=pair;
}
static bool validBindings(char next[][512],bool warn) {
  // Validate the resulting profile including resets before replacing the file.
  static char prior[800][512], oldKeys[800][16][32];
  memset(&bindingWarning,0,sizeof bindingWarning);
  memcpy(oldKeys,keys,sizeof keys);
  int oldCounts[800];
  memcpy(oldCounts,keyCount,sizeof oldCounts);
  memcpy(prior, rows, sizeof rows);
  memcpy(rows, next, sizeof rows);
  refresh();
  bool conflict = false;
  for (int i = 1; i <= count; i++)
    if (movement(i) || !strcmp(names[i], "Walk / Partial press")) {
      for (int j = 1; j <= count; j++)
        for (int m = 0; m < keyCount[i]; m++)
          if (j != i && uses(j, keys[i][m]))
            conflict = true;
    }
  int equip = 0, cycle = 0;
  for (int r = 0; r < savedRows; r++) {
    if (isid(rows[r], "0xca856cec"))
      equip = owner[r];
    if (isid(rows[r], "INPUT_HUD_QUICK_SELECT_NEXT_WHEEL"))
      cycle = owner[r];
  }
  bool clash = false;
  if (equip && cycle)
    for (int j = 0; j < keyCount[equip]; j++)
      clash |= uses(cycle, keys[equip][j]);
  if(warn && !clash && !conflict) {
    int enter=actionGroup("INPUT_ENTER"), drop=actionGroup("INPUT_DROP");
    for(int i=1;i<=count;i++) for(int j=0;j<keyCount[i];j++) {
      bool added=true;
      for(int a=0;a<oldCounts[i];a++) if(!strcmp(oldKeys[i][a],keys[i][j])) added=false;
      if(added) checkSharing(enter,drop,keys[i][j]);
    }
  }
  memcpy(rows, prior, sizeof rows);
  refresh();
  if (clash) {
    strcpy(info, "Equip and switch tabs must use different keys.");
    return false;
  }
  if (conflict) {
    strcpy(info, "Movement keys need an unused key of their own.");
    return false;
  }
  return true;
}
// Keep the two internal Focus actions aligned with the single editable F2 row.
static void syncFocus(char next[][512]) {
  int action = -1, toggle = -1, exitRow = -1;
  for (int r = 0; r < savedRows; ++r) {
    if (isid(next[r], "INPUT_SPECIAL_ABILITY_ACTION")) action = r;
    if (isid(next[r], "INPUT_SPECIAL_ABILITY")) toggle = r;
    if (isid(next[r], "INPUT_SPECIAL_ABILITY_EXIT")) exitRow = r;
  }
  if (action < 0 || toggle < 0 || exitRow < 0) return;
  char *eq = strstr(next[action], " = ");
  if (!eq) return;
  if (next[action][0] == '#') {
    strcpy(next[toggle], "# JF off INPUT_SPECIAL_ABILITY = Unbound");
    strcpy(next[exitRow], "# JF off INPUT_SPECIAL_ABILITY_EXIT = Unbound");
    return;
  }
  char primary[32] = "", secondary[32] = "";
  if (sscanf(eq + 3, "%31[^ ,!^@#]", primary) != 1) return;
  char *comma = strchr(eq, ',');
  if (comma) sscanf(comma + 1, " %31[^ ,!^@#]", secondary);
  if (!comma && strstr(eq, " unless INPUT_MAP_MENU_OPTION + INPUT_SPECIAL_ABILITY_EXIT"))
    strcpy(secondary, !strcmp(primary, "F10") ? "CapsLock" : "F10");
  const char *sep = *secondary ? ", " : "";
  snprintf(next[action], 512, "INPUT_SPECIAL_ABILITY_ACTION = %s%s%s", primary, sep, secondary);
  snprintf(next[toggle], 512, "INPUT_SPECIAL_ABILITY = %s unless INPUT_MAP_MENU_OPTION%s%s", primary, sep, secondary);
  snprintf(next[exitRow], 512, "INPUT_SPECIAL_ABILITY_EXIT = %s%s%s", primary, sep, secondary);
}
static void applyBindings(char next[][512]) {
  syncFocus(next);
  syncInteract(next);
  if (!validBindings(next,true))
    return;
  syncTrailer(next);
  if(bindingWarning.groups) return; // nextRows remains staged until confirmation.
  saveBindings(next);
}
static void saveBindings(char next[][512]) {
  if (!commit(next)) {
    strcpy(info, "Profile changed or unavailable. Restart before editing.");
    return;
  }
  memcpy(rows, next, sizeof rows);
  refresh();
  slot = 0;
  inspect(keys[sel][0]);
  liveShortcuts();
  strcpy(info, restartNeeded() ? "Shortcuts live. Restart for PengVIn bindings."
                               : "Bindings active now.");
}
static const char *label(int k) {
  static char one[2];
  if ((k >= 'A' && k <= 'Z') || (k >= '0' && k <= '9')) {
    one[0] = k;
    return one;
  }
  switch (k) {
  case 35:
    return "End";
  case 186:
    return "Semicolon";
  case 190:
    return "Period";
  case 191:
    return "Slash";
  case 192:
    return "Backquote";
  case 219:
    return "LeftBracket";
  case 220:
    return "Backslash";
  case 221:
    return "RightBracket";
  case 222:
    return "Quote";
  case 20:
    return "CapsLock";
  case 33:
    return "PageUp";
  case 34:
    return "PageDown";
  case 36:
    return "Home";
  case 45:
    return "Insert";
  case 46:
    return "Delete";
  case 187:
    return "Equals";
  case 188:
    return "Comma";
  case 189:
    return "Minus";
  case 8:
    return "Backspace";
  case 9:
    return "Tab";
  case 13:
    return "Enter";
  case 16:
  case 160:
    return "Shift";
  case 17:
  case 162:
    return "Ctrl";
  case 18:
  case 164:
    return "Alt";
  case 32:
    return "Space";
  case 37:
    return "ArrowLeft";
  case 38:
    return "ArrowUp";
  case 39:
    return "ArrowRight";
  case 40:
    return "ArrowDown";
  }
  return "";
}
static int shiftX, shiftY, drag, grab, limitX, limitY;
static bool over(int x, int y, int w, int h) {
  return px >= x && px < x + w && py >= y && py < y + h;
}
static const char *pointed(void) {
  for (int i = 0; i < nhits; i++) {
    struct hit *b = hits + i;
    if (over(b->x, b->y, b->w, b->h))
      return b->key;
  }
  return "";
}
// PengVIn publishes the full held-key snapshot before dispatching edges.
// Don't let an earlier modifier or mouse edge claim an OEM key press.
static int heldSymbol(void) {
  if (!api.input.is_key_down)
    return 0;
  bool minus = api.input.is_key_down(0xbd),
       equals = api.input.is_key_down(0xbb);
  if (minus == equals)
    return 0;
  return minus ? 0xbd : 0xbb;
}
static void answerWarning(bool accept) {
  memset(&bindingWarning,0,sizeof bindingWarning);
  if(accept) saveBindings(nextRows);
  else strcpy(info,"Binding change canceled.");
}
static int warningX(void) { return tab ? 20 : 466; }
static void panelkey(int k) {
  if(bindingWarning.groups) {
    if(k==27 || k==13) answerWarning(k==13);
    return;
  }
  if (edit && (k == 18 || k == 164 || k == 165) && heldSymbol())
    return;

  if (k == 27 && edit && !strcmp(names[sel], "Phone back / Exit")) {
    changeBinding(REPLACE, "Esc");
    return;
  }
  if (k == 27) {
    edit = searching = false;
    *info = 0;
    return;
  }
  if (searching) {
    int n = strlen(query);
    if (k == 8 && n)
      query[n - 1] = 0;
    if (k == 13)
      searching = false;
    if (n < 24 && (k == 32 || (k >= 48 && k <= 57) || (k >= 65 && k <= 90))) {
      query[n] = k;
      query[n + 1] = 0;
    }
    filter();
    return;
  }
  char code[24];
  snprintf(code, sizeof code, "%s", label(k));
  if (k >= 96 && k <= 105)
    snprintf(code, sizeof code, "Numpad%d", k - 96);
  if (k >= 112 && k <= 123)
    snprintf(code, sizeof code, "F%d", k - 111);
  if (!*code)
    return;
  if (edit)
    changeBinding(REPLACE, code);
  else
    choose(code);
}
extern void phone_dot(uint32_t, int);
static const int dots[] = {0x53f3d3, 0xfff8fe, 0xc8b4ed, 0xf470aa, 0xec594d,
                           0xffaa44, 0xffda54, 0x47bd6a, 0x3685f1, 0x9953ef};
static int dot, opacity = 90, slider;
struct range {
  int page, y, min, max, inc, standard;
  atomic_int *setting;
  const char *name, *about;
};
static atomic_int opacityValue = 90;
static struct range sliders[] = {
    {1, 110, 20, 150, 1, 70, &step, "Phone step distance",
     "Mouse counts per step. Lower values move the cursor faster."},
    {1, 251, 10, 100, 1, 90, &opacityValue, "Phone dot opacity",
     "How solid the dot looks when you release the mouse."},
    {2, 110, 1, 10, 1, 5, &level, "Mouse steering speed",
     "Hold Mouse 4 to steer. Release to return to the camera."},
    {4, 301, 60, 230, 10, 120, &travel, "Mouse travel",
     "Move up to lift and down to lower. A fast drop can release the grip."},
    {1, 539, 0, 10, 1, 7, &panSpeed, "Map drag sensitivity",
     "0.0 stops dragging. 1.0 follows the full mouse movement."},
};
static void slide(int i, bool reset) {
  struct range *s = &sliders[i];
  int span = (s->max - s->min) / s->inc;
  *s->setting =
      reset ? s->standard
            : s->min + s->inc * clamp(((px - 24) * span + 198) / 396, span);
  if (s->setting == &opacityValue) {
    opacity = opacityValue;
    phone_dot(dots[dot], opacity);
  }
}
static int profileSlot;
static int confirmAction = -1;
static bool readSlot(FILE *f) {
  for (int r = 0; r < savedRows; r++) {
    char *s = nextRows[r];
    if (!fgets(s, 512, f)) {
      if (!feof(f) || !optionalRow(r))
        return false;
      strcpy(s, rows[r]);
      continue;
    }
    if (!strchr(s, '\n'))
      return false;
    s[strcspn(s, "\r\n")] = 0;
    if (!strncmp(s, "# JF_", 5))
      memmove(s, s + 2, strlen(s + 2) + 1);
    if (!owner[r]) {
      strcpy(s, rows[r]);
      continue;
    }
    const char *orig = body(rows[r]), *end = strstr(orig, " = ");
    if (!end || strncmp(orig, body(s), end - orig + 3))
      return false;
    const char *key = body(s) + (end - orig) + 3;
    if (!strcspn(key, " ,^@!#"))
      return false;
  }
  return fgetc(f) == EOF && !ferror(f);
}
static bool sharedKeysValid(const char *key) {
  static const char *mouse[] = {"LeftClick", "RightClick", "MiddleClick",
                                "Mouse4",    "Mouse5",     "WheelUp",
                                "WheelDown"};
  for (int n = 0; n < 16; n++) {
    size_t len = strcspn(key, " ,^@!#");
    if (!len || len >= 32)
      return false;
    char token[32] = {0};
    memcpy(token, key, len);
    bool known = false;
    for (int i = 0; i < LEN(caps); i++)
      known |= !strcmp(token, caps[i].key);
    for (int i = 0; i < LEN(mouse); i++)
      known |= !strcmp(token, mouse[i]);
    if (!known)
      return false;
    const char *comma = strchr(key, ',');
    if (!comma)
      return true;
    key = comma + 1;
    while (*key == ' ')
      key++;
  }
  return false;
}
#include <sys/stat.h>
// A full RICO backup has comments, non-editable rules and # JF_ shortcuts.
// Match by case-sensitive ID and occurrence; some IDs have multiple contexts.
static bool importRow(int r, const char *line) {
  const char *src = body(line), *eq = strstr(src, " = ");
  if (!eq)
    return false;
  const char *key = eq + 3;
  bool blank = !strcmp(key, "Unbound") && src != line;
  if ((!blank && !sharedKeysValid(key)) ||
      strspn(key, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz01234567"
                  "89_ ,!@^+#") != strlen(key) ||
      (strchr(key, '#') && !strstr(key, " # alt, ")))
    return false;
  strcpy(nextRows[r], line);
  decodeHorn(nextRows[r]);
  return true;
}
static bool importBackup(FILE *f, bool legacy) {
  // Do not reintroduce 1.3.3 defaults that conflict with the newer layout.
  static const char *oldDefaults[] = {
      "INPUT_SWITCH_FIRING_MODE = B",
      "INPUT_VEH_HEADLIGHT = O",
      "INPUT_VEHICLE_MELEE = F",
      "INPUT_VEH_NEXT_RADIO_TRACK = Equals",
      "INPUT_VEH_PREV_RADIO_TRACK = Minus",
      "INPUT_PREV_WEAPON = WheelUp",
      "INPUT_SELECT_PREV_WEAPON = WheelUp",
      "INPUT_NEXT_WEAPON = WheelDown",
      "INPUT_SELECT_NEXT_WEAPON = WheelDown",
      "INPUT_HUD_QUICK_SELECT_AUDIO_VOLUME_DECREASE = Q",
      "INPUT_HUD_QUICK_SELECT_AUDIO_VOLUME_INCREASE = E",
      "INPUT_HUD_QUICK_SELECT_AUDIO_SELECTION_PREV = Q!"};
  bool seen[800] = {0};
  char line[512];
  while (fgets(line, sizeof line, f)) {
    if (!strchr(line, '\n') && !feof(f))
      return false;
    line[strcspn(line, "\r\n")] = 0;
    if (!strncmp(line, "# JF_", 5))
      memmove(line, line + 2, strlen(line + 2) + 1);
    const char *src = body(line), *eq = strstr(src, " = ");
    if (!eq || *src == '#')
      continue;
    size_t n = eq - src + 3;
    for (int r = 0; r < savedRows; r++) {
      if (!owner[r] || strncmp(body(rows[r]), src, n))
        continue;
      if (seen[r])
        continue;
      if (!importRow(r, line))
        return false;
      if (legacy && def[r] >= 0)
        for (int j = 0; j < LEN(oldDefaults); j++)
          if (!strcmp(line, oldDefaults[j]))
            strcpy(nextRows[r], defaults[def[r]]);
      seen[r] = true;
      break;
    }
  }
  for (int r = 0; r < savedRows; r++)
    if (owner[r] && !seen[r] && !optionalRow(r))
      return false;
  return !ferror(f);
}
// Share only editable rows. Local metadata and unlisted RICO rules stay local.
static bool shareBindings(const char *dest, bool importing) {
  char tmp[4160];
  snprintf(tmp, sizeof tmp, "%s.XXXXXX", dest);
  FILE *f;
  if (importing) {
    struct stat st;
    if (stat(dest, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size > 512 * 800)
      return false;
    f = fopen(dest, "r");
  } else {
    int fd = mkstemp(tmp);
    if (fd < 0)
      return false;
    f = fdopen(fd, "w");
    if (!f) {
      close(fd);
      unlink(tmp);
      return false;
    }
  }
  if (!f)
    return false;
  const char *header = "# Native Input 2.0 bindings";
  char line[512];
  bool ok = true;
  if (importing) {
    memcpy(nextRows, rows, sizeof rows);
    ok = fgets(line, sizeof line, f) != NULL;
    if (ok) {
      line[strcspn(line, "\r\n")] = 0;
      bool legacy = !strcmp(line, "# Native Input 1.3.3 for PengVIn RICO");
      if (legacy || !strcmp(line, "# Native Input 2.0 for PengVIn RICO")) {
        ok = importBackup(f, legacy);
        fclose(f);
        return ok;
      }
      ok = !strcmp(line, header);
    }
  } else
    fprintf(f, "%s\n", header);
  for (int r = 0; ok && r < savedRows; r++) {
    if (!owner[r])
      continue;
    if (!importing) {
      fprintf(f, "%s\n", rows[r]);
      continue;
    }
    do {
      if (!fgets(line, sizeof line, f) || (!strchr(line, '\n') && !feof(f))) {
        ok = false;
        break;
      }
      line[strcspn(line, "\r\n")] = 0;
    } while (retiredControl(line) || isid(line, "INPUT_MULTIPLAYER_INFO") ||
             isid(line, "INPUT_OPEN_EMOTE_WHEEL") ||
             isid(line, "INPUT_VEH_PREV_RADIO") || isid(line, "0xe2b557a3") ||
             isid(line, "INPUT_HUD_QUICK_SELECT_NEXT_ITEM") ||
             isid(line, "INPUT_HUD_QUICK_SELECT_PREV_ITEM"));
    if (!ok && feof(f) && optionalRow(r)) {
      ok = true;
      continue;
    }
    if (!ok)
      break;
    const char *orig = body(rows[r]), *end = strstr(orig, " = ");
    if (!end || strncmp(orig, body(line), end - orig + 3)) {
      ok = false;
      break;
    }
    ok = importRow(r, line);
  }
  if (importing && fgetc(f) != EOF)
    ok = false;
  ok = ok && !ferror(f);
  ok = fclose(f) == 0 && ok;
  if (!importing) {
    ok = ok && rename(tmp, dest) == 0;
    if (!ok)
      unlink(tmp);
  }
  return ok;
}
#include "picker.h"
static void profileAction(int action) {
  if (!safe || !savedRows) {
    strcpy(info, "Active bindings unavailable.");
    return;
  }
  char dest[4130];
  snprintf(dest, sizeof dest, "%s.slot%d", path, profileSlot + 1);
  if (action == 3 || action == 4) {
    confirmAction = -1;
    openPicker(action == 4);
    return;
  }
  if (action != confirmAction &&
      (action == 2 || (action == 0 && access(dest, F_OK) == 0))) {
    confirmAction = action;
    strcpy(info, action == 2 ? "Click Reset again to restore active defaults."
                             : "Click Save again to overwrite this profile.");
    return;
  }
  confirmAction = -1;
  if (action == 0) {
    snprintf(info, sizeof info,
             writeProfile(dest, rows) ? "Profile %d saved."
                                      : "Cannot save profile %d.",
             profileSlot + 1);
    return;
  }
  memcpy(nextRows, rows, sizeof rows);
  if (action == 1) {
    FILE *f = fopen(dest, "r");
    if (!f) {
      strcpy(info, "No saved profile in this slot.");
      return;
    }
    bool ok = readSlot(f);
    fclose(f);
    if (!ok) {
      strcpy(info, "Incomplete or incompatible profile.");
      return;
    }
  } else {
    for (int r = 0; r < savedRows; r++)
      if (owner[r] && def[r] >= 0)
        strcpy(nextRows[r], defaults[def[r]]);
  }
  applyBindings(nextRows);
}
#ifdef NI_DEBUG
static atomic_int auditCommand,auditProgress;
#endif
static void settingsClick(void) {
#ifdef NI_DEBUG
  if (tab==3 && over(24,294,552,28)) {
    auditCommand=px<300 ? 1 : -1;
    return;
  }
#endif
  if (tab == 3 && over(24, 670, 552, 28)) {
    profileAction(clamp((px - 24) * 5 / 552, 4));
    return;
  }
  confirmAction = -1;
  if (tab == 3 && over(24, 634, 552, 28))
    profileSlot = clamp((px - 24) / 184, 2);
  for (int i = 0; i < LEN(sliders); i++)
    if (tab == sliders[i].page && over(20, sliders[i].y + 36, 560, 34)) {
      if (px >= 498)
        slide(i, true);
      else if (px <= 430) {
        drag = 3;
        slider = i;
        slide(i, false);
      }
      return;
    }
  if (tab == 1 && over(24, 498, 552, 32)) {
    cursorMode = px >= 300;
    followCursor = false;
  }
  if (tab == 1 && over(24, 218, 552, 34)) {
    dot = clamp((px - 24) * 10 / 552, 9);
    phone_dot(dots[dot], opacity);
  }
  if (tab == 3 && over(24, 148, 552, 30)) {
    advanced = px >= 300;
    filter();
  }
  if (tab == 3 && over(24, 219, 552, 30))
    shiftX = shiftY = 0;
  if (tab == 3 && over(24, 382, 552, 28)) {
    treadmillEnabled = px >= 300;
    dialSeen = 0;
    meterAt = 0;
  }
  if (tab == 3 && over(24, 464, 552, 30)) {
    touchEnabled = px >= 300;
    phone = false;
    click = mx = my = 0;
    watch(false);
  }
  if (tab == 3 && over(24, 551, 552, 30))
    gymMode = px >= 300 ? 0 : 2;
}
static void pointer(int x, int y, unsigned edge, int wheel) {
  if(bindingWarning.groups) {
    drag=0;
    px=clamp(px+x,tab ? 599 : 1491);
    py=clamp(py+y,799);
    int l=warningX();
    if(edge&1) {
      if(over(l+24,470,238,44)) answerWarning(false);
      else if(over(l+274,470,262,44)) answerWarning(true);
    }
    return;
  }
  if (!(previous & 1))
    drag = 0;
  if (drag == 1) {
    shiftX = clamp(shiftX + x + limitX, 2 * limitX) - limitX;
    shiftY = clamp(shiftY + y + limitY, 2 * limitY) - limitY;
    return;
  }
  px = clamp(px + x, tab ? 599 : 1491);
  py = clamp(py + y, 799);
  if (drag == 3) {
    slide(slider, false);
    return;
  }
  if (drag == 2) {
    offset = clamp((py - 232 - grab) * extent / 472, extent - 472);
    return;
  }
  if (edit) {
    if (edge & 2) {
      int symbol = heldSymbol();
      if (symbol) {
        panelkey(symbol);
        return;
      }
    }
    const char *cap = pointed();
    if ((edge & 1) && *cap) {
      if (strncmp(cap, "Num ", 4) && strcmp(cap, "Num") && strcmp(cap, "Win") &&
          strcmp(cap, "Menu") && strcmp(cap, "Brk") && strcmp(cap, "PrtSc") &&
          strcmp(cap, "ScrLk"))
        changeBinding(REPLACE, cap);
      return;
    }
    const char *m[] = {"LeftClick", "RightClick", "MiddleClick", "Mouse4",
                       "Mouse5"};
    for (int i = 0; i < 5; i++)
      if (edge & (1 << i)) {
        changeBinding(REPLACE, m[i]);
        return;
      }
    if (wheel)
      changeBinding(REPLACE, wheel > 0 ? "WheelUp" : "WheelDown");
    return;
  }
  if (wheel && !tab) {
    if (sel && keyCount[sel] > 2 &&
        over(414, 232 + rowY[sel] - offset, 78, 38)) {
      slot = slot < 1 ? 1 : slot + (wheel > 0 ? -1 : 1);
      if (slot < 1)
        slot = keyCount[sel] - 1;
      if (slot >= keyCount[sel])
        slot = 1;
      inspect(keys[sel][slot]);
      return;
    }
    if (over(890, 392, 582, 312))
      first = clamp(first + (wheel > 0 ? -22 : 22),
                    total ? ((total - 1) / 22) * 22 : 0);
    else
      offset = clamp(offset + (wheel > 0 ? -114 : 114), extent - 472);
  }
  if (!(edge & 3))
    return;
  searching = false;
  if (tab != 3 || !over(24, 670, 552, 28))
    confirmAction = -1;
  *info = 0;
  if (py < 58) {
    if (px > (tab ? 542 : 1434))
      menu = false;
    else
      drag = 1;
    return;
  }
  if (over(20, 60, 560, 38)) {
    int next = (px - 20) / 125;
    if (!tab && next)
      px = clamp(px - 446, 599);
    else if (tab && !next)
      px += 446;
    tab = next;
    nhits = 0;
    return;
  }
  if (tab) {
    settingsClick();
    return;
  }
  if (over(20, 112, 560, 36)) {
    searching = true;
    if (px >= 546) {
      *query = 0;
      filter();
    }
    return;
  }
  if (over(20, 158, 560, 61)) {
    category = (py >= 191 ? 5 : 0) + (px - 20) / 113;
    filter();
    return;
  }
  if (over(564, 232, 16, 472) && extent > 472) {
    drag = 2;
    grab = py - 232 - offset * 472 / extent;
    if (grab < 0 || grab > 472 * 472 / extent) {
      grab = 0;
      offset = clamp((py - 232) * extent / 472, extent - 472);
    }
    return;
  }
  if (over(20, 232, 542, 472)) {
    for (int j = 0; j < size; j++) {
      int i = list[j], y0 = 232 + rowY[i] - offset;
      if (!over(20, y0, 542, 38))
        continue;
      int prev = sel;
      sel = i;
      slot = px >= 414 && px < 492 ? (prev == i && slot > 1 ? slot : 1) : 0;
      if (slot >= keyCount[i] && !expandable(i)) {
        if (slot == 1) {
          slot = 0;
          inspect(keys[i][0]);
          return;
        }
        slot = 0;
      }
      inspect(keys[i][slot]);
      if (px >= 529) {
        changeBinding(CLEAR, "");
        return;
      }
      if (px >= 496) {
        changeBinding(RESET, "");
        return;
      }
      if (px >= 330 && px < 492) {
        if (edge & 2) {
          if (slot < keyCount[i])
            changeBinding(REMOVE, "");
        } else if (slot < keyCount[i] || expandable(i))
          edit = true;
      }
      return;
    }
  }
  if (over(890, 438, 582, 242)) {
    int n = first + (px >= 1181 ? 11 : 0) + (py - 438) / 22;
    if (n < total && detail[n] > 0) {
      char key[48];
      strcpy(key, selected);
      jump(detail[n]);
      inspect(key);
    }
    return;
  }
  const char *k = pointed();
  if (*k)
    choose(k);
}
typedef const pengvin_overlay_t Surface;
static float ox, oy, z, font;
#define MINT 0x65e4ca
#define INK 0x211837
#define LILAC 0xc8b4ed
#define WHITE 0xfff8fe
#define RGB(c)                                                                 \
  (((c) >> 16) & 255) / 255.f, (((c) >> 8) & 255) / 255.f, ((c) & 255) / 255.f
static void box(Surface *o, int x, int y, int w, int h, int c, float a) {
  o->rect(o->ctx, ox + x * z, oy + y * z, w * z, h * z, RGB(c), a, 0);
}
static void words(Surface *o, int x, int y, int w, int height, const char *s,
                  int color, float sz, bool center) {
  if (!*s)
    return;
  pengvin_utf8_t t = {(const uint8_t *)s, strlen(s)};
  float scale = font * sz / 19, tw = strlen(s) * sz * .54f * z, th = sz * z;
  if (o->measure)
    o->measure(o->ctx, t, scale, &tw, &th);
  if (tw > w * z && tw > 0) {
    float r = w * z / tw;
    scale *= r;
    th *= r;
    tw *= r;
  }
  o->text(o->ctx, ox + x * z + (center ? (w * z - tw) / 2 : 0),
          oy + (y + height * .5f) * z - th * .5f, t, scale, RGB(color), 1, 0);
}
#define LEFT(x, y, w, h, s, c, f) words(o, x, y, w, h, s, c, f, false)
#define MID(x, y, w, h, s, c, f) words(o, x, y, w, h, s, c, f, true)
static const char *shortName(const char *k) {
  static const char *pairs[][2] = {{"LeftClick", "LMB"},
                                   {"RightClick", "RMB"},
                                   {"MiddleClick", "MMB"},
                                   {"WheelUp", "Wheel Up"},
                                   {"WheelDown", "Wheel Dn"},
                                   {"ArrowUp", "Up"},
                                   {"ArrowDown", "Dn"},
                                   {"ArrowLeft", "Left"},
                                   {"ArrowRight", "Right"},
                                   {"Mouse4", "Mouse 4"},
                                   {"Mouse5", "Mouse 5"},
                                   {"Minus", "-"},
                                   {"Equals", "="}};
  for (int i = 0; i < LEN(pairs); i++)
    if (!strcmp(k, pairs[i][0]))
      return pairs[i][1];
  return k;
}
static void keycap(Surface *o, int x, int y, int w, int h, const char *k,
                   const char *mark, bool round) {
  hit(x, y, w, h, k);
  bool used = false, modified = false;
  for (int i = 1; i <= count; i++)
    if (visible(i) && uses(i, k)) {
      used = true;
      modified |= changed[i];
    }
  bool focus = !strcmp(k, selected);
  int color = focus ? MINT : modified ? LILAC : used ? WHITE : INK;
  float alpha = used || focus ? 1 : .55;
  if (round && y < 448) {
    for (int j = 0; j < ceilf(h * z); j++) {
      float d = fmaxf(0, 448 - y - (j + .5f) / z),
            inset = 56 - sqrtf(fmaxf(0, 3136 - d * d));
      float l = fmaxf(x, 710 + inset), r = fminf(x + w, 830 - inset);
      if (r > l)
        o->rect(o->ctx, ox + l * z, oy + y * z + j, (r - l) * z, 1, RGB(color),
                alpha, 0);
    }
  } else
    box(o, x, y, w, h, color, alpha);
  if (over(x, y, w, h))
    box(o, x, y + h - 3, w, 3, MINT, 1);
  if (!strncmp(k, "Arrow", 5))
    mark = shortName(k);
  MID(x + 2, y, w - 4, h, mark, used || focus ? INK : LILAC, 14);
}
static void keyboard(Surface *o) {
  LEFT(620, 60, 840, 38, "ALL KEYS IN USE", WHITE, 19);
  box(o, 620, 97, 852, 1, LILAC, .5);
  for (int i = 0; i < LEN(caps); i++) {
    const struct keycap *b = &caps[i];
    keycap(o, roundf(b->x), roundf(b->y), roundf(b->w), roundf(b->h), b->key,
           b->mark, false);
  }
  o->rect(o->ctx, ox + 710 * z, oy + 392 * z, 120 * z, 194 * z, RGB(INK), .5,
          56 * z);
  keycap(o, 710, 392, 42, 82, "LeftClick", "LMB", true);
  keycap(o, 755, 392, 30, 26, "WheelUp", "Up", true);
  keycap(o, 755, 421, 30, 26, "MiddleClick", "MMB", true);
  keycap(o, 755, 450, 30, 24, "WheelDown", "Dn", true);
  keycap(o, 788, 392, 42, 82, "RightClick", "RMB", true);
  keycap(o, 654, 484, 53, 26, "Mouse5", "Mouse 5", false);
  keycap(o, 654, 513, 53, 26, "Mouse4", "Mouse 4", false);
  box(o, 890, 392, 582, 312, INK, .53);
  char keep[48];
  strcpy(keep, selected);
  int saved = first;
  const char *hover = pointed();
  if (!edit && *hover && strcmp(keep, hover))
    inspect(hover);
  if (!*selected)
    MID(892, 392, 578, 312,
        "Point at a key to see what it does. Click it to keep it.", LILAC, 16);
  else {
    LEFT(906, 392, 380, 46, shortName(selected), WHITE, 24);
    if (total > 22) {
      char p[48];
      snprintf(p, sizeof p, "Scroll    %d / %d", first / 22 + 1,
               (total + 21) / 22);
      LEFT(1335, 392, 130, 46, p, LILAC, 15);
    }
    if (!total)
      LEFT(906, 438, 540, 28, "No visible actions on this key", LILAC, 16);
    for (int n = 0; n < 22 && n + first < total; n++) {
      int i = detail[n + first], x = 898 + n / 11 * 291, y = 438 + n % 11 * 22;
      if (!i)
        continue;
      if (i > 0 && (i == sel || over(x, y, 275, 22)))
        box(o, x, y, 275, 22, i == sel ? MINT : LILAC, .33);
      LEFT(x + 8, y, 265, 22, i < 0 ? heads[-i] : names[i],
           i < 0 ? MINT : WHITE, i < 0 ? 14 : 17);
    }
  }
  if (!edit && *hover && strcmp(keep, hover)) {
    inspect(keep);
    first = saved;
  }
}
static void restoreIcon(Surface *o, int x, int y, int color) {
  for (int i = 0; i <= 36; i++) {
    float a = -.3f + i * .134f;
    o->rect(o->ctx, ox + (x + 6 * cosf(a) - .9f) * z,
            oy + (y + 6 * sinf(a) - .9f) * z, 1.9 * z, 1.9 * z, RGB(color), 1,
            0);
  }
  for (int i = 0; i < 5; i++)
    box(o, x - i, y - 6 - i, 2, 2 * i + 1, color, 1);
}
static void bindings(Surface *o) {
  box(o, 600, 58, 1, 654, LILAC, .3);
  box(o, 20, 112, 560, 36, INK, .62);
  LEFT(34, 112, 510, 36,
       *query      ? query
       : searching ? "Type to search"
                   : "Click here to search",
       searching ? MINT : LILAC, 17);
  if (*query)
    MID(546, 112, 32, 36, "×", WHITE, 23);
  for (int i = 0; i < 10; i++) {
    int x = 20 + 113 * i % 565, y = i < 5 ? 158 : 191;
    box(o, x, y, 109, 28, i == category ? MINT : INK,
        i == category         ? 1
        : over(x, y, 109, 28) ? .85
                              : .45);
    MID(x + 3, y, 103, 28, cats[i], i == category ? INK : WHITE, 15);
  }
  if (o->push_clip && o->pop_clip)
    o->push_clip(o->ctx, ox + 20 * z, oy + 232 * z, 560 * z, 472 * z);
  int last = 0;
  for (int j = 0; j < size; j++) {
    int i = list[j], y = 232 + rowY[i] - offset;
    if (section[i] != last) {
      last = section[i];
      if (y >= 232 && y < 738) {
        int line = 28 + strlen(heads[last]) * 11;
        LEFT(24, y - 34, line - 24, 34, heads[last], MINT, 17);
        box(o, line, y - 17, 562 - line, 1, LILAC, .36);
      }
    }
    if (y < 195 || y >= 704)
      continue;
    bool pick = i == sel, hover = over(20, y, 542, 38);
    if (pick || hover)
      box(o, 20, y + 1, 542, 36, pick ? WHITE : LILAC, pick ? 1 : .23);
    LEFT(32, y, 290, 38, names[i], pick ? INK : WHITE, 18);
    for (int a = 0; a < 2; a++) {
      int n = pick && a == 1 && slot > 1 ? slot : a;
      bool wait = edit && pick && n == slot, empty = n >= keyCount[i];
      if (empty && (!expandable(i)))
        break;
      int x = 330 + 84 * a;
      bool active = pick && slot == n;
      int color = wait ? MINT : active ? MINT : changed[i] ? LILAC : WHITE;
      box(o, x, y + 5, 78, 28, empty && !wait ? (pick ? INK : LILAC) : color,
          empty && !wait ? .2 : 1);
      char label[90];
      snprintf(label, sizeof label, "%s",
               wait    ? "Press key"
               : empty ? "+"
                       : shortName(keys[i][n]));
      if (a == 1 && keyCount[i] > 2 && !wait)
        snprintf(label, sizeof label, "%s +%d", shortName(keys[i][n]),
                 keyCount[i] - 2);
      MID(x + 2, y + 5, 74, 28, label,
          wait     ? INK
          : empty  ? (pick ? INK : LILAC)
          : active ? INK
                   : INK,
          empty && !wait ? 23 : 16);
    }
    restoreIcon(o, 511, y + 19,
                pick                   ? INK
                : over(495, y, 33, 38) ? MINT
                                       : LILAC);
    MID(529, y, 29, 38, "X", pick ? INK : LILAC, 17);
  }
  if (o->push_clip && o->pop_clip)
    o->pop_clip(o->ctx);
  if (!size)
    LEFT(32, 242, 500, 38, "No matching actions", LILAC, 18);
  if (extent > 472) {
    box(o, 570, 232, 8, 472, INK, .5);
    box(o, 570, 232 + offset * 472 / extent, 8, 472 * 472 / extent, LILAC, .95);
  }
  keyboard(o);
  box(o, 0, 712, 1492, 88, INK, .76);
  char line[1024];
  snprintf(line, sizeof line, "%s", sel ? names[sel] : "Select an action");
  for (int j = 0; j < keyCount[sel]; j++) {
    strcat(line, j ? ", " : "   /   ");
    strcat(line, shortName(keys[sel][j]));
  }
  LEFT(24, 715, 1420, 28,
       edit    ? "Press a key or mouse button. Esc cancels."
       : *info ? info
               : line,
       WHITE, 17);
  int shared = 0;
  line[0] = 0;
  for (int i = 1; i <= count; i++)
    if (i != sel && visible(i) && uses(i, selected)) {
      if (shared < 4) {
        strcat(line, shared ? ", " : "Also used by   ");
        strncat(line, names[i], 100);
      }
      shared++;
    }
  if (shared > 4)
    snprintf(line + strlen(line), sizeof line - strlen(line), " and %d more",
             shared - 4);
  if (sel && keyCount[sel] > 2 && over(414, 232 + rowY[sel] - offset, 78, 38))
    strcpy(line, "Scroll over the second slot to choose an alternate key.");
  LEFT(24, 742, 1420, 24, line, MINT, 16);
  box(o, 0, 770, 1492, 1, LILAC, .5);
  LEFT(24, 771, 147, 29, "Left click  change", WHITE, 15);
  LEFT(173, 771, 220, 29, "Right click  remove", WHITE, 15);
  box(o, 454, 777, 16, 16, LILAC, 1);
  LEFT(480, 771, 240, 29, "Not the default", WHITE, 15);
}
static void caption(Surface *o, int top, const char *name, const char *about) {
  if (over(12, top - 2, 576, 70)) {
    box(o, 12, top - 2, 576, 70, INK, .4);
    box(o, 12, top - 2, 4, 70, MINT, 1);
  }
  LEFT(24, top, 552, 20, name, WHITE, 20);
  LEFT(24, top + 20, 552, 18, about, LILAC, 15);
}
static void choice(Surface *o, int top, const char *label, int idx, int n,
                   bool on) {
  int x = 24 + idx * 552 / n, w = 552 / n - 4;
  box(o, x, top + 38, w, 28, on ? MINT : INK, on ? 1 : .62);
  MID(x, top + 38, w, 28, label, on ? INK : WHITE, 16);
}
static void options(Surface *o) {
  for (int j = 0; j < LEN(sliders); j++) {
    struct range *s = sliders + j;
    if (s->page != tab)
      continue;
    caption(o, s->y, s->name, s->about);
    int val = *s->setting, amt = (val - s->min) * 396 / (s->max - s->min),
        mid = s->y + 52;
    box(o, 24, mid - 3, 396, 6, INK, .86);
    if (amt)
      box(o, 24, mid - 3, amt, 6, MINT, 1);
    o->rect(o->ctx, ox + (14 + amt) * z, oy + (mid - 10) * z, 20 * z, 20 * z,
            RGB(WHITE), 1, 10 * z);
    char buf[32];
    if (s->setting == &panSpeed)
      snprintf(buf, sizeof buf, "%d.%d", val / 10, val % 10);
    else
      snprintf(buf, sizeof buf, "%d%s", val,
               s->setting == &opacityValue ? "%" : "");
    MID(424, mid - 14, 70, 28, buf, WHITE, 16);
    box(o, 500, mid - 14, 76, 28, INK, .7);
    restoreIcon(o, 538, mid, WHITE);
  }
  if (tab == 1) {
    caption(o, 181, "Phone dot color",
            "Choose the color of the pointer on the phone.");
    for (int i = 0; i < LEN(dots); i++) {
      int x = 24 + (2 * i + 1) * 552 / 20;
      if (i == dot)
        o->rect(o->ctx, ox + (x - 14) * z, oy + 219 * z, 28 * z, 28 * z,
                RGB(WHITE), 1, 14 * z);
      o->rect(o->ctx, ox + (x - 10) * z, oy + 223 * z, 20 * z, 20 * z,
              RGB(dots[i]), 1, 10 * z);
    }
    caption(o, 460, "Use mouse cursor to move in map",
            "On disables WASD in the map. Drag to pan and scroll to zoom.");
    choice(o, 460, "Off", 0, 2, !cursorMode);
    choice(o, 460, "On", 1, 2, cursorMode);
    LEFT(24, 340, 552, 30, touch ? "PHONE TOUCH" : "DIRECTIONAL FALLBACK", MINT,
         17);
    LEFT(24, 373, 552, 24, "Choose touch or keyboard controls in Settings.",
         WHITE, 16);
    LEFT(24, 399, 552, 24, "Tap, drag or scroll. Right click goes back.", WHITE,
         16);
  }
  if (tab == 2) {
    LEFT(24, 210, 552, 30, "CARS / BIKES / BOATS", MINT, 17);
    LEFT(24, 245, 552, 24,
         "Mouse steering uses A and D. Keep those keys for driving.", WHITE,
         16);
  }
  if (tab == 3) {
    caption(o, 110, "Binding list",
            "Show specialized shortcuts and context actions.");
    choice(o, 110, "Standard", 0, 2, !advanced);
    choice(o, 110, "All actions", 1, 2, advanced);
    caption(o, 181, "Panel position", "Drag the title bar to move the panel.");
    choice(o, 181, "Center panel", 0, 1, false);
#ifdef NI_DEBUG
    char report[100];
    snprintf(report,sizeof report,"%d / %d. Run all traces gameplay for 90s. Stop ends trace.",(int)auditProgress,count);
    caption(o,256,"Input diagnostics",report);
    choice(o,256,"Run all",0,2,false);
    choice(o,256,"Stop",1,2,false);
#else
    LEFT(24, 256, 552, 22, "Click a key to find actions. Search includes specialized actions.", WHITE, 16);
    LEFT(24, 280, 552, 22, "Use + for an alternate and the circular arrow to reset.", WHITE, 16);
    LEFT(24, 304, 552, 22, "Add-on shortcuts apply now. PengVIn keys need a restart.", WHITE, 16);
#endif
    caption(o, 344, "Treadmill/cycle function",
            "Mouse dial during cardio. Requires Gym mouse controls.");
    choice(o, 344, "Off", 0, 2, !treadmillEnabled);
    choice(o, 344, "On", 1, 2, treadmillEnabled);
    caption(o, 426, "Phone touchscreen",
            "Off uses arrows, Enter and Backspace or Esc.");
    choice(o, 426, "Off", 0, 2, !touchEnabled);
    choice(o, 426, "On", 1, 2, touchEnabled);
    caption(o, 513, "Gym mouse controls",
            "On detects workouts. Hold Grip and move up or down.");
    choice(o, 513, "Off", 0, 2, gymMode == 2);
    choice(o, 513, "On", 1, 2, gymMode == 0);
    caption(o, 596, "Binding profiles",
            "Import replaces active bindings. Saved slots stay intact.");
    const char *slots[] = {"Profile 1", "Profile 2", "Profile 3"},
               *actions[] = {"Save", "Load", "Reset", "Export", "Import"};
    for (int i = 0; i < 3; i++) {
      choice(o, 596, slots[i], i, 3, i == profileSlot);
    }
    for (int i = 0; i < 5; i++)
      choice(o, 632, actions[i], i, 5, confirmAction == i && *info);
    LEFT(24, 704, 552, 34,
         *info             ? info
         : restartNeeded() ? "Restart pending for PengVIn bindings."
                           : "Select a slot to save or load bindings.",
         MINT, 16);
  }
  if (tab == 4) {
    box(o, 12, 110, 576, 106, INK, .75);
    MID(24, 115, 552, 38, "EXPERIMENTAL", MINT, 24);
    LEFT(24, 161, 552, 23, "Enable gym mouse controls in Settings.", WHITE, 16);
    LEFT(24, 185, 552, 23, "Adjust mouse travel below.", WHITE, 16);
  }
  box(o, 0, 748, 600, 52, INK, .7);
  LEFT(24, 748, 552, 52, "Panel settings last for this session.", LILAC, 16);
}
static void drawPanel(uintptr_t u, Surface *o) {
  if (!o || !o->text || !o->rect || o->width <= 0 || o->height <= 0)
    return;
  screenW = o->width;
  screenH = o->height;
  if (!menu && !phone && gymActive && weightMode && grip && gymMode == 0 && !meterVisible()) {
    float q = fminf(o->width / 1920.f, o->height / 1080.f);
    float x = roundf(o->width * .804f), y = roundf(o->height * .54f);
    float half = 84*q, level = fminf(1, fmaxf(-1, liftMeter / 1000.f));
    o->rect(o->ctx,x-8*q,y-half,16*q,2*half,RGB(0x20121d),.84f,0);
    o->rect(o->ctx,x-6*q,y-fmaxf(0,level)*(half-2*q),12*q,fabsf(level)*(half-2*q),RGB(0xeb6a7c),1,0);
    o->rect(o->ctx,x-8*q,y-q,16*q,2*q,RGB(0xffedf6),1,0);
  }
  if (!menu)
    return;
  pthread_mutex_lock(&lock);
  nhits = 0;
  int width = tab ? 600 : 1492;
  z = fminf(o->width / 1532, o->height / 850);
  limitX = fmaxf(0, (o->width / z - 1492) / 2);
  limitY = fmaxf(0, (o->height / z - 800) / 2);
  shiftX = clamp(shiftX + limitX, 2 * limitX) - limitX;
  shiftY = clamp(shiftY + limitY, 2 * limitY) - limitY;
  ox = (o->width - width * z) * .5f + shiftX * z;
  oy = (o->height - 800 * z) * .5f + shiftY * z;
  float w = 0, h = 0;
  if (o->measure)
    o->measure(o->ctx, PENGVIN_UTF8_LIT("Hg"), 1, &w, &h);
  font = 19 * z / (h > 0 ? h : 19);
  box(o, 0, 0, width, 800, 0x372450, .93);
  box(o, 0, 0, width, 58, INK, .75);
#ifdef NI_DEBUG
  LEFT(24, 0, width - 100, 58, "NATIVE INPUT 2.6.3 TEST BUILD 20 R2  /  INPUT AUDIT", WHITE, 21);
#else
  LEFT(24, 0, width - 100, 58, "NATIVE INPUT 2.6.3", WHITE, 21);
#endif
  MID(width - 58, 0, 58, 58, "×", WHITE, 32);
  const char *tabs[] = {"KEY BINDINGS", "MOUSE / CAMERA", "STEERING",
                        "SETTINGS", "LAB"};
  for (int i = 0; i < 5; i++) {
    int x = 20 + 125 * i, n = i == 4 ? 60 : 125;
    MID(x + 4, 60, n - 8, 34, tabs[i], i == tab ? WHITE : LILAC, 17);
    box(o, x, 98 - (i == tab ? 4 : 1), n, i == tab ? 4 : 1,
        i == tab ? MINT : LILAC, i == tab ? 1 : .5);
  }
  if (!tab)
    bindings(o);
  else
    options(o);
  if(bindingWarning.groups) {
    int l=warningX();
    char title[110];
    snprintf(title,sizeof title,"%s would control %d actions",bindingWarning.key,bindingWarning.groups);
    box(o,0,0,width,800,0x100b1c,.78);
    box(o,l,262,560,276,INK,1);
    box(o,l,262,560,4,0xffbf73,1);
    LEFT(l+24,280,512,26,"SHARED KEY WARNING",0xffbf73,16);
    LEFT(l+24,310,512,34,title,WHITE,21);
    if(bindingWarning.vehicle) {
      LEFT(l+24,352,512,26,"Enter Vehicle and Drop Carried Item share this key.",WHITE,17);
      LEFT(l+24,378,512,26,"You may smash a window instead of opening the car.",WHITE,17);
    } else {
      LEFT(l+24,352,512,26,"Too many actions on one key can cause missed inputs",WHITE,17);
      LEFT(l+24,378,512,26,"or trigger the wrong action.",WHITE,17);
    }
    LEFT(l+24,414,512,28,"Use separate keys for actions you need at the same time.",LILAC,16);
    box(o,l+24,470,238,44,0x533d70,1);
    box(o,l+274,470,262,44,MINT,1);
    MID(l+24,470,238,44,"Cancel  (Esc)",WHITE,17);
    MID(l+274,470,262,44,"Assign anyway  (Enter)",INK,17);
  }
  box(o, px - 5, py - 5, 11, 11, INK, 1);
  box(o, px - 3, py - 3, 7, 7, MINT, 1);
  pthread_mutex_unlock(&lock);
}
