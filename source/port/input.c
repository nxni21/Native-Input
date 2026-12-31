#define _GNU_SOURCE
// GPL-3.0-or-later. Linux input adapter for JF PC Native Controls.
#include "pengvin_mod.h"
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
extern int steer(bool active, int dx, float speed);
static pengvin_host_api_t api;
static atomic_bool phone, steering, menu;
static atomic_int mx, my, click, level = 5, step = 70;
static atomic_uint previous;
static int held, turn, mapHeld;
static atomic_long phoneGuard, phoneBackGuard;
static atomic_uint mapClickHeld;
static atomic_bool driverClick;
static int dragDistance;
static atomic_int pendingPin;
static double pinTime;
static double left, gap;
static atomic_bool touchEnabled = true, phoneContext;
static atomic_uint phoneHeld[256];
#include "hooks.h"
#include "map.h"
#include <ctype.h>
#include <math.h>
#include <pthread.h>
#include <unistd.h>
#include "diagnostics.h"
#include "lift.h"
static atomic_bool hot;
#define NI_ICON_LOG
#include "ring_prompt.h"
static atomic_uint ringMask;
static char cue[4][24];
#include "panel.h"
#include "canvas.h"
#include "controls.h"
#include "context.h"
#include "horn.h"
static atomic_bool mapBlocked[256];
static bool mapMouseMode(void) {
  unsigned ctx = mapContext;
  return cursorMode && !menu && !phone &&
         (onMap() || hostMap ||
          ((ctx & (1u << MAPMOVE)) && (ctx & (1u << MAPOK))));
}
static bool blockMapMovement(unsigned k, bool down) {
  // Movement keys must stay exclusive in the startup RICO file. Forward
  // sidebar commands only to the title and pair releases across map exits.
  if (!down) {
    if (!atomic_exchange(&mapBlocked[k], false)) return false;
    if (locationHeld[k]) mapKey(k, false);
    return true;
  }
  if (mapBlocked[k]) return true;
  if (menu || phone || !movementKey(k))
    return false;
  bool list = legend && (hostMap || onMap());
  if (!list && !mapMouseMode()) return false;
  mapBlocked[k] = true;
  // Keyboard panning owns WASD outside the list when cursor mode is off.
  // Use the same Cancel workaround as Left Arrow, never Esc on the map.
  int out = binds[FORWARD][k] ? primary[LOCUP] : binds[BACK][k] ? primary[LOCDOWN] :
            binds[RIGHTKEY][k] ? primary[LOCOPEN] : list ? primary[MAPEXIT] : 0;
  if (out > 0 && out < 256 && out != k && api.input_ext.inject_key &&
      api.input_ext.inject_key(api.input_ext.ctx, out, true)) {
    locationHeld[k] = out;
    requestMapCenter();
    followCursor = false;
    if (binds[RIGHTKEY][k]) legend = true;
    if (binds[LEFTKEY][k]) legend = false;
  }
  return true;
}
// Send navigation directly to the paired pad, bypassing shared gameplay
// bindings.
// Viewfinder and phone grid share the shutter. Only the grid offers entry.
static bool cameraView(unsigned ctx) {
  return !menu && !onMap() && (ctx & (1u<<SHUTTER)) &&
         !((ctx & (1u<<VIEWENTER)) && (ctx & (1u<<PHONEOPEN)));
}
static int filterQueue;
static unsigned filterPad;
static long filterDeadline;
static void filterPoll(bool camera, int wheel, long now, bool (*send)(unsigned,unsigned,float)) {
  if (!camera) filterQueue = 0;
  if (filterPad && (!camera || now >= filterDeadline)) {
    send(filterPad,11,0);
    filterPad = 0;
    filterDeadline = now + 25;
  }
  if (!camera) return;
  if (wheel) filterQueue = fmax(-8,fmin(8,filterQueue + (wheel>0 ? 1 : -1)));
  if (!filterPad && filterQueue && now >= filterDeadline) {
    unsigned pad = filterQueue>0 ? 0x3003 : 0x3001;
    if (send(pad,7,1)) {
      filterPad=pad;
      filterDeadline=now+55;
    }
    filterQueue += filterQueue>0 ? -1 : 1;
  }
}
// The full-screen viewer replaces phone Select with a live zoom action.
// Only own edges which started in that viewer. A held zoom must not turn
// into an Accept tap when the button is released.
#define PHOTO_ZOOM_ID 0x53296b75u
static unsigned promptAction(unsigned picture, bool pair, bool interaction);
// The H shortcut opens an image viewer with Back but no Zoom action.
// Only recognize that layout after a successful Gallery request.
static atomic_long galleryDeadline;
static atomic_bool galleryDirect;
static void galleryRequest(long now) {
  galleryDeadline=now+3000;
}
static void galleryViewTick(long now,bool ready) {
  if(!ready || menu || hostMap || onMap() || !(phone || phoneContext)) {
    galleryDirect=false;
    if(!ready || menu || hostMap || onMap() || now>=galleryDeadline) galleryDeadline=0;
    return;
  }
  if(!galleryDirect && !galleryDeadline) return;
  if(promptAction(101,false,false)==0x43dbf61f) {
    galleryDeadline=0;
    galleryDirect=false;
  } else if(galleryDeadline && now>=galleryDeadline) galleryDeadline=0;
  else if(galleryDeadline && promptAction(103,false,false)==0x308588e6) {
    galleryDirect=true;
    galleryDeadline=0;
    diag("gallery direct viewer active (Back without Select)\n");
  }
}
static bool photoViewer(void) {
  return (phone || phoneContext) && !menu && !hostMap && !onMap() &&
         (galleryDirect || promptAction(109,false,false)==PHOTO_ZOOM_ID);
}
enum { PHOTO_ZOOM=1, PHOTO_PREV=2, PHOTO_NEXT=4 };
static atomic_uchar photoKeys[256];
static atomic_uint photoHeld, photoEdges;
static bool photoKey(unsigned k,bool down) {
  unsigned bit=photoKeys[k];
  if(bit) {
    if(!down) {
      photoKeys[k]=0;
      atomic_fetch_and(&photoHeld,~bit);
    }
    return true;
  }
  if(!down || !(phone || phoneContext) || binds[PHONEBACK][k]) return false;
  bit=binds[GALLERYZOOM][k]?PHOTO_ZOOM:binds[PHONELEFT][k]?PHOTO_PREV:
      binds[PHONERIGHT][k]?PHOTO_NEXT:0;
  if(!bit || !photoViewer()) return false;
  if(bit==PHOTO_ZOOM && promptAction(109,false,false)!=PHOTO_ZOOM_ID) return false;
  photoKeys[k]=bit;
  atomic_fetch_or(&photoHeld,bit);
  atomic_fetch_or(&photoEdges,bit);
  diag("gallery press action=%u\n",bit);
  return true;
}
static void photoTick(long now,bool ready,bool (*send)(unsigned,unsigned,float)) {
  static unsigned pad;
  static long until;
  static bool zoom;
  galleryViewTick(now,ready);
  unsigned edge=atomic_exchange(&photoEdges,0);
  if(!edge && !photoHeld && !pad && !zoom) return;
  bool viewer=ready && photoViewer();
  if(!viewer) photoHeld=0;
  unsigned state=viewer ? (photoHeld|edge) : 0;
  if(state & PHOTO_ZOOM) {
    bool sent=controlId(PHOTO_ZOOM_ID,1.f);
    if(!zoom) diag("gallery zoom begin id=%08x sent=%d\n",PHOTO_ZOOM_ID,sent);
    zoom=true;
  } else if(zoom) {
    // Native control overrides expire at the end of each frame.
    diag("gallery zoom end\n");
    zoom=false;
  }
  unsigned next=(state & PHOTO_PREV)?0x3003:(state & PHOTO_NEXT)?0x3001:0;
  if(pad && (!viewer || (next && next!=pad) || (!next && now>=until))) {
    send(pad,11,0);
    diag("gallery release pad=%u\n",pad);
    pad=0;
  }
  if(viewer && next && !pad) {
    bool sent=send(next,7,1);
    if(sent) {pad=next; until=now+55;}
    diag("gallery browse pad=%u sent=%d\n",next,sent);
  }
}
static unsigned bindingCap(unsigned k);
static bool phoneForm(void) {
  if (!phone || !phoneContext || !touchEnabled || menu || hostMap || onMap()) return false;
  unsigned accept=bindingCap(primary[FRONTSELECT]), back=bindingCap(primary[MENUBACKKEY]);
  return accept && back && promptAction(accept,false,false)==0x43dbf61f &&
         promptAction(back,false,false)==0x308588e6;
}
// Use the existing phone tap queue. Never repeat Select or Back.
static atomic_uint adjustOwner;
static atomic_long adjustDue;
static void adjustRepeat(long now) {
  unsigned k=adjustOwner;
  if(!k) return;
  if(!phoneHeld[k] || !phoneForm() || galleryDirect || cameraView(mapContext)) {
    adjustOwner=0;
    return;
  }
  if(now<adjustDue || click || held || gap>0) return;
  click=binds[PHONERIGHT][k]?39:37;
  adjustDue=now+105;
}
static bool phoneKey(unsigned k, bool down) {
  if((!down && adjustOwner==k) || (down && (binds[PHONEBACK][k] || binds[PHONEACCEPT][k])))
    adjustOwner=0;
  unsigned button = phoneHeld[k];
  if (button) {
    if (!down) {
      button = atomic_exchange(&phoneHeld[k], 0);
      if (button > 1)
        pairedEvent(button, 11, 0.f);
    }
    return true;
  }
  if (down && cameraView(mapContext) && (binds[PHONERIGHT][k] || binds[PHONELEFT][k])) {
    filterPoll(true,binds[PHONERIGHT][k] ? -1 : 1,milliseconds(),pairedEvent);
    phoneHeld[k]=1;
    return true;
  }
  if (down && (binds[CAMIN][k] || binds[CAMOUT][k]) && cameraView(mapContext)) {
    button = binds[CAMIN][k] ? 0x3000 : 0x3002;
    if (!pairedEvent(button,7,1)) return false;
    phoneHeld[k]=button;
    return true;
  }
  if (!down || menu || !(phoneContext || phone))
    return false;
  if (binds[PHONEBACK][k]) {
    if (phone && touchEnabled) {
      click = 27;
      phoneHeld[k] = 1;
      return true;
    }
    button = 0x3005;
  } else if (binds[PHONEUP][k]) button=0x3000;
  else if (binds[PHONERIGHT][k]) button=0x3001;
  else if (binds[PHONEDOWN][k]) button=0x3002;
  else if (binds[PHONELEFT][k]) button=0x3003;
  else if (binds[PHONEACCEPT][k]) button=0x3006;
  else return false;
  if (touchEnabled && touch && button != 0x3005) {
    // Let the selectable phone form use the same pad queue as a gesture.
    if ((button==0x3001 || button==0x3003 || button==0x3006) && phoneForm()) {
      click=button==0x3001 ? 39 : button==0x3003 ? 37 : 13;
      if(button==0x3001 || button==0x3003) {
        phoneHeld[k]=1;
        adjustDue=milliseconds()+300;
        adjustOwner=k;
      }
      diag("phone form key=%u pad=%u\n",k,button);
    }
    phoneHeld[k] = 1;
  }
  else if (pairedEvent(button, 7, 1.f))
    phoneHeld[k] = button;
  else
    return false;
  return true;
}
// Own both edges even if a menu opens between press and release.
static atomic_bool shortcutHeld[256];
static atomic_bool digitPending;
static bool keypadContext(unsigned ctx) {
  return !(ctx & ((1u << PLAY) | (1u << VEHACCEL) | (1u << MAPMOVE) |
                  (1u << MAPOK) | (1u << HOTX) | (1u << WEAPON_TAB))) &&
         (ctx & (1u << CONTEXT_ACTION)) &&
         (ctx & ((1u << MINI_ACTION) | (1u << MINI_QUIT)));
}
static bool interactionPair(unsigned picture);
static unsigned bindingCap(unsigned k);
static atomic_long usedItemAt, beerUntil;
static atomic_bool bottleHand, weaponEquipped;
static atomic_bool throwActive, propAimHeld;
static atomic_int shopRelay[256], beerHeld;
static atomic_bool focusPending, motorcycle;
static atomic_int bikeRelay[256];
static void releaseBike(void);
// PengVIn SDK vehicles.rs, VehicleCategory::Motorcycles (title 1.0.2.1).
// The player-level bike predicate can stay false even while riding.
static bool motorcycleModel(uint64_t model) {
  switch (model) {
  case 0x64C00B97DCD65192ULL: // aphid
  case 0xBBE573F0B7DA49A8ULL: // double
  case 0xC63881012176A9D4ULL: // enduro
  case 0x94A0AD092C470C9DULL: // avarus
  case 0x502184DCCEADEC47ULL: // manchez
  case 0x10D323D555AC74DBULL: // sanchez
  case 0x736D06980A834213ULL: // carbonrs
  case 0xA4E829B7E368EF47ULL: // nimbe
  case 0x074C429DDE950BC5ULL: // sfb1000
  case 0x303FCE14BF767611ULL: // alvinov1
  case 0x87B6C9B709DD0B2FULL: // esskey
  case 0x3E6C5CF47EB6609DULL: // lectro
  case 0x036FE6FD0A3959A0ULL: // pulsebike
  case 0x5CC62112F58B4E42ULL: // ragno
  case 0xC7F646CD87F9A2F4ULL: // fcr
  case 0x0664E3ECEF2012C2ULL: // cliffhanger
  case 0xA31EFFE428B7274CULL: // nightblade2
  case 0x9E726DFFC8D22DECULL: // sovereign107
  case 0xABC6A0AF403D7B74ULL: // zombieb
    return true;
  default:
    break;
  }
  uint64_t bike[4]={};
  return model && hornCall(0xDEDA33888CCE42E0ULL,&model,1,bike) && (bike[0]&255);
}
// Cars and bicycles report both HORN and PUSHBIKE_FRONT_BRAKE. Match
// PengVIn lobo-claus ride.rs by checking the actual vehicle's left pedal.
static void bikePoll(long now) {
  static long next;
  bool riding = mapContext & (1u << VEHACCEL);
  if (riding && now < next) return;
  next = riding ? now + 150 : 0;
  uint64_t ped[4]={}, vehicle[4]={}, index[4]={};
  static uint64_t lastModel;
  uint64_t model[4]={};
  bool found=false, motor=false;
  if (riding && hornCall(0x6471F11FF69D8A77ULL,NULL,0,ped) && ped[0] &&
      hornCall(0xE5D157829F6B52FEULL,ped,3,vehicle) && vehicle[0]) {
    vehicle[2]=action_id("pedal_l");
    found=hornCall(0x3893EDB145357016ULL,vehicle,3,index) && (int32_t)index[0]>=0;
    if (!found && hornCall(0x6DEF2C9A2589560CULL,vehicle,2,model))
      motor=motorcycleModel(model[0]);
  }
  if (model[0]!=lastModel) {
    diag("ride model=%016llx motorcycle=%d\n",(unsigned long long)model[0],motor);
    lastModel=model[0];
  }
  bool wasPedal=atomic_exchange(&pedalBike,found);
  bool wasMotor=atomic_exchange(&motorcycle,motor);
  if (wasPedal!=found || wasMotor!=motor) {
    if (wasPedal || wasMotor) releaseBike();
    diag("vehicle pedal=%d motorcycle=%d\n",found,motor);
  }
}
static void releaseBike(void) {
  for (int i=1;i<256;i++) {
    int k=atomic_exchange(&bikeRelay[i],0);
    if (k) api.input_ext.inject_key(api.input_ext.ctx,k,false);
  }
}
// TV and Watch expose GAMEOK, GAMEUP and MAPINPUT without vehicle or
// gameplay actions. Keep the native menu arrows instead of injecting WAS.
static bool tvMenu(unsigned ctx) {
  return ctx == ((1u << GAMEOK) | (1u << GAMEUP) | (1u << MAPINPUT));
}
static bool seatedPhonePrompt(void) {
  const unsigned script=0x76a273f9;
  return mapContext==0x13ca01f9 && !menu && !phone && !phoneContext &&
         promptAction(116,false,false)==script && promptAction(100,false,false)==script &&
         promptAction(127,false,false)==script && promptAction(143,false,false)!=script;
}
static bool tvControls(unsigned ctx) {
  if (tvMenu(ctx)) return true;
  const unsigned script=0x76a273f9;
  return ctx==0x13ca01f9 && promptAction(143,false,false)==script &&
         (promptAction(127,false,false)==script ||
          promptAction(bindingCap(primary[INTERACTKEY]),false,false)==script) &&
         (tvTrigger || promptAction(103,false,false)==script);
}
// Use the original repeat path except for on-foot Down, where the
// physical arrow also invokes Stand. Pulse only its volume action.
static atomic_bool tvDownHeld,tvDownEdge;
static long tvRepeatAt;
static bool tvPulse(long now,bool edge,bool held) {
  if(edge || (held && now>=tvRepeatAt)) {
    tvRepeatAt=now+(edge?300:105);
    return true;
  }
  return false;
}
static bool tvPad;
static void tvTick(bool ready,bool (*send)(unsigned,unsigned,float)) {
  bool active=ready && !menu && !phone && !phoneContext && !hostMap;
  seatedPhoneIcon=active && seatedPhonePrompt();
  bool edge=atomic_exchange(&tvDownEdge,false);
  if(active && (edge || tvDownHeld) && !tvMenu(mapContext) && tvControls(mapContext) &&
      tvPulse(milliseconds(),edge,tvDownHeld)) {
    bool sent=control("INPUT_GAME_MENU_DOWN",1.f);
    diag("tv down pulse sent=%d ctx=%x\n",sent,(unsigned)mapContext);
  }
  // Entering Watch changes context while the physical trigger is held.
  if(!active || (mapContext!=0x13ca01f9 && !tvMenu(mapContext))) tvTrigger=false;
  bool want=tvTrigger;
  if(want!=tvPad) {
    if(!send(0x3009,3,want?1.f:0.f)) {
      if(want) tvTrigger=false;
      diag("script RMB trigger dispatch failed held=%d\n",want);
      return;
    }
    tvPad=want;
    diag("script RMB trigger held=%d\n",want);
  }
}
static bool tvMouse(unsigned before,unsigned b) {
  if(tvTrigger) {
    if(!(b&2)) tvTrigger=false;
    return !((before^b)&~2u);
  }
  // The prompt can change to Interact while the trigger is still held.
  if((b&2) && !(before&2) && !menu && !phone && !phoneContext && !hostMap &&
      !bottleHand && !propAimHeld && mapContext==0x13ca01f9 &&
      promptAction(110,false,false)==0x76a273f9) {
    diag("script RMB prompt captured ctx=%x\n",(unsigned)mapContext);
    tvTrigger=true;
    return true;
  }
  return false;
}
static bool shopMenu(unsigned ctx) {
  if (tvMenu(ctx)) return false;
  return (ctx & (1u << GAMEOK)) && (ctx & (1u << GAMEUP)) &&
         !(ctx & ((1u << PLAY)|(1u << FRONTOK)|(1u << MAPMOVE)|(1u << MAPOK)|(1u << PHONEOPEN)));
}
static bool promptMatch(unsigned picture, bool pair);
static bool arrowRelay(unsigned k, bool down) {
  if (k != 38 && k != 40 && !binds[MENULEFTKEY][k] && !shopRelay[k]) return false;
  int out = shopRelay[k];
  if (out) {
    if (!down) {
      shopRelay[k] = 0;
      api.input_ext.inject_key(api.input_ext.ctx, out, false);
    }
    return true;
  }
  if (!down || !shopMenu(mapContext) || menu || phone || phoneContext || onMap()) return false;
  out = primary[k == 38 ? FORWARD : k == 40 ? BACK : LEFTKEY];
  if (out <= 0 || out == (int)k || out == 38 || out == 40 || !api.input_ext.inject_key ||
      !api.input_ext.inject_key(api.input_ext.ctx, out, true)) return false;
  diag("shop nav key=%u movement=%d ctx=%x\n",k,out,(unsigned)mapContext);
  shopRelay[k] = out;
  return true;
}
static unsigned readPrompt(unsigned,bool,bool,bool *);
static unsigned promptAction(unsigned picture, bool pair, bool interaction);
static atomic_bool signalPending, galleryPending, npcPending, inspectPending;
static atomic_bool npcHeld, npcUnarmed, provokePending, greetPending;
static atomic_long npcStart;
// A zoom press belongs to Inspect until physical release. Let PengVIn
// sample a neutral button before sending R3 so attack never sees the hold.
enum ZoomExit { ZOOM_FREE, ZOOM_DRAIN, ZOOM_BLOCK };
static atomic_int zoomExit;
static bool drainZoom(unsigned buttons) {
  if (zoomExit == ZOOM_FREE) return false;
  if (!(buttons & buttonMask(INSPECTHOLD))) {
    zoomExit = ZOOM_FREE;
    return false;
  }
  zoomExit = ZOOM_BLOCK;
  return true;
}
static bool inspectView(unsigned ctx) {
  return (ctx & (1u << INSPECT_ZOOM)) && !(ctx & ((1u << VEHACCEL) | (1u << MAPMOVE) | (1u << SHUTTER))) &&
         !menu && !phone && !phoneContext && !onMap() && !hostMap;
}
static bool itemPress(unsigned k, unsigned buttons, long now);
static atomic_int itemHeld;
static atomic_bool breakPending;
// RydeMe uses the passenger's left trigger, not the driver's Locals
// D-pad hold. The same prompt ID also appears on foot, so require both.
#define RIDE_PROMPT 0x4445b0feu
static atomic_uint rideKey;
static atomic_bool ridePending;
static bool ridePad;
static bool rideScreen(void) {
  return mapContext==0x12420821 && !menu && !phone && !phoneContext &&
         !hostMap && !onMap() && !hot && !gymActive && !radioActive(milliseconds());
}
static bool ridePrompt(void) {
  if(!rideScreen()) return false;
  unsigned cap=bindingCap(firstBind(CARAIM));
  return (cap && promptAction(cap,false,false)==RIDE_PROMPT) ||
         (cap!=110 && promptAction(110,false,false)==RIDE_PROMPT);
}
static bool rideEdge(unsigned k,bool down) {
  if (rideKey==k && k) {
    if(!down) rideKey=0;
    return true;
  }
  if(!down || !binds[CARAIM][k] || !ridePrompt()) return false;
  rideKey=k;
  ridePending=true;
  npcPending=false;
  npcStart=0;
  diag("rydeme driver press vk=%u prompt=%08x ctx=%x\n",k,RIDE_PROMPT,(unsigned)mapContext);
  return true;
}
static void rideTick(bool ready,bool (*send)(unsigned,unsigned,float)) {
  bool press=atomic_exchange(&ridePending,false);
  bool valid=ready && rideScreen();
  if(!valid) rideKey=0;
  bool want=valid && (press || rideKey);
  if(ridePad==want) return;
  bool ok=send(0x3009,3,want?1.f:0.f);
  if(ok || !ready) ridePad=want;
  diag("rydeme driver trigger=%d sent=%d ctx=%x\n",want,ok,(unsigned)mapContext);
}
// Gallery can be rendered as a D-pad Up script row with H as its
// live keyboard picture. Keep physical H available outside that prompt.
static atomic_bool galleryPadPending;
static bool galleryPadHeld;
static bool galleryPadPrompt(void) {
  return !npcHeld && !tvTrigger && !phoneContext && !phone &&
         promptAction(4,false,false)==0x76a273f9;
}
static void galleryPadTick(bool ready,bool (*send)(unsigned,unsigned,float)) {
  bool press=atomic_exchange(&galleryPadPending,false);
  bool active=ready && !menu && !phone && !phoneContext && !hostMap &&
              !gymActive && !hot && (mapGameplay(mapContext) || (mapContext & (1u << VEHACCEL)));
  // Vehicle Gallery uses raw D-pad Up, which the host labels with a
  // shared vehicle binding. Only replace the picture while that row is live.
  bool vehicleGallery=active && (mapContext & (1u<<VEHACCEL)) &&
                      !onMap() && !npcStart && !rideKey && galleryPadPrompt();
  unsigned art=vehicleGallery ? bindingCap(primary[GALLERYKEY]) : 0;
  if(atomic_exchange(&vehicleGalleryCap,art)!=art)
    diag("vehicle gallery icon cap=%u ctx=%x\n",art,(unsigned)mapContext);
  bool want=active && (press || (galleryPadHeld && hornDown(GALLERYKEY) && galleryPadPrompt()));
  if(want!=galleryPadHeld) {
    bool ok=send(0x3000,want?7:11,want?1.f:0.f);
    if(ok && want) galleryRequest(milliseconds());
    if(ok) galleryPadHeld=want;
    diag("gallery D-pad up held=%d sent=%d\n",want,ok);
  }
}
// The extra bag exposes Drop on Square. Keep the vehicle key off
// that shared pad route and drive only Enter until release or menu entry.
static atomic_uint bagDoorHeld;
static atomic_bool bagDoorTap;
static bool bagDoorContext(void) {
  unsigned cap=bindingCap(primary[BAGDROPKEY]);
  return cap && mapContext==0x13ca01f9 && !menu && !phone && !phoneContext &&
         !hostMap && !onMap() && !hot && !gymActive &&
         promptAction(cap,false,false)==0xa9f2f468 &&
         promptAction(bindingCap(primary[CARDOORKEY]),false,false)==0;
}
static void bagDoorTick(bool ready) {
  bool tap=atomic_exchange(&bagDoorTap,false);
  if(!ready || (!tap && !bagDoorHeld) || !bagDoorContext()) return;
  bool ok=control("INPUT_ENTER",1.f);
  if(tap) diag("bag vehicle enter isolated sent=%d\n",ok);
}
static bool gameplayKey(unsigned k, bool down, unsigned repeat) {
  if(k && bagDoorHeld==k) {
    if(!down) bagDoorHeld=0;
    return true;
  }
  if(down && !repeat && binds[CARDOORKEY][k] && !binds[BAGDROPKEY][k] && bagDoorContext()) {
    bagDoorHeld=k;
    bagDoorTap=true;
    return true;
  }
  if (bikeRelay[k]) {
    if (!down) {
      int target=atomic_exchange(&bikeRelay[k],0);
      if (target) api.input_ext.inject_key(api.input_ext.ctx,target,false);
    }
    return true;
  }
  if (cameraView(mapContext) && (binds[FILTERNEXT][k] || binds[FILTERPREV][k])) {
    if (down && !repeat) filterPoll(true,binds[FILTERNEXT][k]?1:-1,milliseconds(),pairedEvent);
    return true;
  }
  if(k>=37 && k<=40) {
    if(k==40 && tvDownHeld) {
      if(!down) tvDownHeld=false;
      return true;
    }
    if(down && !shortcutHeld[k] && !shopRelay[k] && !menu && !phone &&
       !phoneContext && !hostMap && tvControls(mapContext)) {
      if(k!=40 || tvMenu(mapContext)) return false;
      if(!repeat) tvDownHeld=tvDownEdge=true;
      return true;
    }
  }
  if (arrowRelay(k, down)) return true;
  if (!down && itemHeld == (int)k) itemHeld = 0;
  if (!down && beerHeld == (int)k) beerHeld = 0;
  if (!down)
    return atomic_exchange(&shortcutHeld[k], false);
  if (shortcutHeld[k])
    return true;
  if (repeat || menu || phone || phoneContext || hostMap || onMap() ||
      gymActive || hot || radioActive(milliseconds()))
    return false;
  unsigned ctx = mapContext;
  bool driving = (ctx & (1u << VEHACCEL)) && !shopMenu(ctx);
  bool foot = !driving && mapGameplay(ctx) && (ctx & (1u << PHONE_AVAILABLE));
  if (!driving && (binds[FIREKEY][k] || binds[THROWKEY][k] || binds[BREAKKEY][k]) &&
      itemPress(k,previous,milliseconds())) {
    shortcutHeld[k] = true;
    return true;
  }
  // Consume the entire physical press (including repeats and release) so
  // neither vehicle exit nor the shared Triangle binding reaches the car.
  if (driving && (rideKey || ((previous & buttonMask(CARAIM)) && (npcHeld || npcPending || npcStart))) &&
      (binds[PROVOKE][k] || binds[LOCKON_NEG][k] || binds[GREETKEY][k] || binds[LOCKON_POS][k])) {
    shortcutHeld[k] = true;
    if (binds[PROVOKE][k] || binds[LOCKON_NEG][k]) provokePending = true;
    else greetPending = true;
    return true;
  }
  // Exit follows the F2 Inspect binding even when zoom sets RICO_AIMING.
  if (binds[INSPECTKEY][k] && inspectView(ctx) && !scopeHeld) {
    if (previous & buttonMask(INSPECTHOLD)) zoomExit = ZOOM_DRAIN;
    inspectPending = shortcutHeld[k] = true;
    return true;
  }
  // Preserve D-pad suppression. Relay only the assigned indicator action.
  if (driving && binds[SIGNALLEFT][k])
    signalPending = true;
  if (binds[GALLERYKEY][k] && (foot || driving)) {
    bool visible=false;
    unsigned id=readPrompt(bindingCap('H'),false,false,&visible);
    bool pad=!visible && galleryPadPrompt();
    long seen=galleryIconAt;
    bool live=seen && milliseconds()-seen<120;
    diag("gallery key=%u visible=%d id=%x pad=%d live=%d ctx=%x\n",k,visible,id,pad,live,ctx);
    if(pad) {
      galleryPadPending=shortcutHeld[k]=true;
      return true;
    }
    if(!visible && live) visible=true;
    if (visible) {
      galleryPending = shortcutHeld[k] = true;
      return true;
    }
  }
  if (driving && !shopMenu(ctx) && (k == 33 || k == 34)) {
    shortcutHeld[k] = true;
    return true;
  }
  if (driving && (cycling(ctx) || motorcycle) && api.input_ext.inject_key) {
    unsigned modifier = k==160 ? 16 : k==162 ? 17 : k;
    bool swap = binds[motorcycle ? MOTOLEAN : BIKEFAST][modifier];
    // PengVIn expects the physical modifier codes as output.
    int out = swap ? 162 : binds[WHEELIE][modifier] ? 160 : 0;
    if (out && out!=k && api.input_ext.inject_key(api.input_ext.ctx,out,true)) {
      bikeRelay[k]=out;
      if (motorcycle) diag("motorcycle swap vk=%u to=%d\n",k,out);
      return true;
    }
  }
  if ((foot || driving) && binds[FOCUSKEY][k] && api.memory.read) {
    shortcutHeld[k]=true;
    focusPending=true;
    return true;
  }
  // Take Beer shares the use-item action. Once a drink is held, the
  // secondary prompt (Put Down/Open or Throw) belongs to gameplay.
  // Only the actual Use Item binding may drink in that context.
  if (foot && binds[TAKEBEER][k]) {
    unsigned item = primary[USEITEM];
    if (bindingCap(item) && promptMatch(bindingCap(item), false) &&
        (binds[USEITEM][k] || (!interactionPair(bindingCap(item)) &&
                              !bottleHand && !promptMatch(interactionSource,false)))) {
      beerHeld = k;
      usedItemAt = milliseconds();
      beerUntil = usedItemAt + 100;
      shortcutHeld[k] = true;
      diag("interaction=take_item camera_suppressed=%d\n", binds[POVKEY][k]);
      return true;
    }
  }
  if (binds[USEITEM][k] && bindingCap(k) &&
      interactionPair(bindingCap(k)))
    usedItemAt = milliseconds();
  if (binds[DIGITKEY][k] || binds[INTERACTKEY][k]) {
    if (!driving && !foot)
      diag("JF digit candidate ctx=%x keypad=%d\n", ctx, keypadContext(ctx));
    if (keypadContext(ctx)) {
      if (binds[DIGITKEY][k])
        digitPending = true;
      shortcutHeld[k] = true;
      return true;
    }
  }
  // PengVIn translates held arrows into D-pad state independently of F2.
  if ((foot && (k == 38 || k == 39 || k == 40)) ||
      (driving && (k == 37 || k == 38 || k == 40))) {
    shortcutHeld[k] = true;
    return true;
  }
  return false;
}
// PengVIn holds d-pad right for the panel. Only supply the RB edge.
static atomic_uint panelOwner;
static atomic_bool panelPending;
static bool panelHeld(void) {
  if (menu || phone || phoneContext || onMap() || hostMap || gymActive || hot) return false;
  return hornDown(PANELHOLD) || (binds[PANELHOLD][18] && api.input.is_key_down &&
          (api.input.is_key_down(164) || api.input.is_key_down(165)));
}
static bool panelEdge(unsigned k,bool down) {
  if (panelOwner==k && k) {
    if (!down) panelOwner=0;
    return true;
  }
  if (!down || !binds[PANELNEXT][k] || !panelHeld() || panelOwner) return false;
  panelOwner=k;
  panelPending=true;
  return true;
}
static void panelTick(long now,bool ready,bool (*send)(unsigned,unsigned,float)) {
  static long release;
  bool active=ready && panelHeld();
  panelSource=bindingCap(primary[COVERPAD]);
  panelCap=active ? bindingCap(primary[PANELNEXT]) : 0;
  if (!active) {
    panelPending=false;
    if (!ready) panelOwner=0;
    else if (hornDown(PANELNEXT)) {
      uint64_t args[]={0,action_id("INPUT_SWITCH_CHARACTER"),1},out[4]={};
      hornCall(0xF863094301664992ULL,args,3,out);
    }
  }
  if (release && (!active || now>=release) && send(0x300b,11,0)) release=0;
  if (active && !release && atomic_exchange(&panelPending,false)) {
    bool sent=send(0x300b,7,1);
    if (sent) release=now+55;
    diag("character selector next key=%d cap=%u sent=%d\n",primary[PANELNEXT],panelCap,sent);
  }
}
static bool dispatchKey(uintptr_t u, uint8_t k, bool down, uint16_t repeat,
                uint8_t mods) {
  if (pickerPid && down)
    return true;
  if (menu && down && !repeat && (k == 0xbd || k == 0xbb)) {
    pthread_mutex_lock(&lock);
    panelkey(k);
    pthread_mutex_unlock(&lock);
    return true;
  }
  // Capture gameplay fallbacks only, leaving text fields, overlays and
  // shortcuts outside gameplay alone. Keep ownership through key-up.
  if (panelEdge(k,down)) return true;
  if (rideEdge(k,down)) return true;
  if (suppressedKey[k]) {
    if (!down) suppressedKey[k]=false;
    return true;
  }
  // The trunk menu displays Option and held Exit together. The pad
  // Square fallback otherwise activates Option even with a separate key.
  if (down && !repeat && !mods && mapContext==0xa0820 && !menu && !phone &&
      !phoneContext && !hostMap && !onMap() && binds[SQUAREHOME][k] &&
      !binds[MENUOPTIONKEY][k] && primary[MENUOPTIONKEY] &&
      promptAction(bindingCap(primary[MENUOPTIONKEY]),false,false)==0xfbd7b3e6 &&
      promptAction(bindingCap(27),false,false)==0x9304938d) {
    suppressedKey[k]=true;
    diag("trunk suppressed Square fallback vk=%u option=%d\n",k,primary[MENUOPTIONKEY]);
    return true;
  }
  bool gameplay = !menu && !phone && !phoneContext && !onMap() && !hostMap &&
      !hot && !gymActive && !radioActive(milliseconds()) &&
      ((mapContext & (1u<<VEHACCEL)) || (playing && (mapContext & (1u<<PHONE_AVAILABLE))));
  if (gameplay && down && !repeat) {
    if (binds[BACK][k] && (rideKey || ridePrompt())) {
      suppressedKey[k]=true;
      diag("rydeme passenger back suppressed\n");
      return true;
    }
    if (profileReady && !assignedKey[k] &&
        ((k>='A' && k<='Z') || (k>='0' && k<='9') || (k>=112 && k<=123))) {
      suppressedKey[k]=true;
      return true;
    }
    // A shared View/Map shortcut must not emit a View button or a feed tap.
    if (binds[OPENMAP][k] && binds[VIEWKEY][k]) {
      long now=milliseconds();
      directMapRequest=now;
      requested=now;
      suppressedKey[k]=true;
      diag("map direct request ctx=%x view_suppressed=1\n",(unsigned)mapContext);
      return true;
    }
  }
  if (!menu && !phone && !repeat && down && (binds[PAUSEKEY][k] || binds[FRONTSELECT][k]))
    diag("frontend action=%s context=%x\n", binds[PAUSEKEY][k] ? "pause" : "accept", (unsigned)mapContext);
  if (photoKey(k,down)) return true;
  if ((binds[CAMIN][k] || binds[CAMOUT][k] || binds[PHONERIGHT][k] || binds[PHONELEFT][k]) && (phoneHeld[k] || cameraView(mapContext)))
    return phoneKey(k,down);
  if ((phoneHeld[k] || phoneContext || phone) && phoneKey(k,down)) return true;
  if (gameplayKey(k, down, repeat))
    return true;
  if (combatKey(k, down, repeat))
    return true;
  if (blockMapMovement(k, down))
    return true;
  if (contextKey(k, down, repeat))
    return true;
  if ((!menu || !down) && mapKey(k, down))
    return true;
  bool panelKey = binds[PANEL][k];
  if (!down && binds[STEER][k])
    keySteer = steering = false;
  if (!down && binds[GRIP][k])
    keyGrip = false;
  if (!down && forwarded[k])
    return forwardAlt(k, false);
  if (!menu && forwardAlt(k, down))
    return true;
  if (!menu && (mapContext & (1u << VEHACCEL)) && binds[STEER][k]) {
    keySteer = down;
    steering = down;
    return true;
  }
  if (!menu && gymActive && weightMode && binds[GRIP][k]) {
    keyGrip = down;
    grip = down;
    return true;
  }
  if (!menu && gymActive && (binds[LIFT][k] || binds[PUSH][k])) {
    if (down && !repeat)
      effort = true;
    return true;
  }
  if (!panelKey && !menu)
    return false;
  if (down && !repeat) {
    pthread_mutex_lock(&lock);
    if(menu && bindingWarning.groups) {
      if(panelKey) answerWarning(false);
      else panelkey(k);
    } else if ((panelKey && !edit) || (k == 27 && !edit && !searching)) {
      confirmAction = -1;
      menu = !menu;
      diag("editor open=%d restart_needed=%d\n", menu, restartNeeded());
      edit = searching = false;
      steering = false;
      mx = my = click = 0;
    } else
      panelkey(k);
    pthread_mutex_unlock(&lock);
  }
  return true;
}
#ifdef NI_DEBUG
static void traceEdge(unsigned k,bool down,bool captured);
#endif
static bool key(uintptr_t u,uint8_t k,bool down,uint16_t repeat,uint8_t mods) {
  bool captured=dispatchKey(u,k,down,repeat,mods);
#ifdef NI_DEBUG
  if (!repeat) traceEdge(k,down,captured);
#endif
  return captured;
}
// PengVIn 0x7c (LMB) can show a generic interaction with no pad
// source. A generic click alone does not identify a door or held item.
// Resolve the action from the visible prompt, including script-specific IDs.
static unsigned readPrompt(unsigned picture, bool pair, bool interaction, bool *visible) {
  uintptr_t h, entries;
  uint32_t size, count;
#define READ_D(a, v) read_title((a), (uint8_t *)&(v), sizeof(v))
  if (!api.memory.read || !api.title_base || api.title_image_size < 0x7bc5de0 ||
      !READ_D(api.title_base + 0x7bc5dd8, h) || !h || !READ_D(h, entries) ||
      !entries || !READ_D(h + 8, size) || size != 0x58 ||
      !READ_D(h + 12, count) || count > 64)
    return false;
  unsigned action = 0;
  bool other = false;
  unsigned interact = primary[INTERACTKEY];
  unsigned cap = bindingCap(interact);
  for (unsigned i = 0; i < count; ++i) {
    uint32_t row[22];
    if (!READ_D(entries + i * size, row) || row[19] != 1 ||
        row[4] == UINT32_MAX)
      continue;
    if (row[0] == picture || (interaction && picture==109 && row[0]==37)) {
      // Script prompts can have a key picture without an action binding.
      if (visible && (row[14] & 2)) *visible = true;
      if ((row[14] & 2) && row[2] && row[2] != UINT32_MAX &&
          (!interaction || row[2] == 0x76a273f9))
        action = row[2];
    }
    else if (row[0] == 127 || (cap && row[0] == cap))
      other = true;
  }
#undef READ_D
  return pair && !other ? 0 : action;
}
static unsigned promptAction(unsigned picture, bool pair, bool interaction) {
  return readPrompt(picture,pair,interaction,NULL);
}
static bool npcPrompt(void) {
  bool visible = false;
  unsigned id = readPrompt(116,false,false,&visible);
  diag("vehicle RMB up_visible=%d action=%x ctx=%x\n",visible,id,(unsigned)mapContext);
  return visible;
}
static bool promptMatch(unsigned picture, bool pair) {
  return promptAction(picture, pair, true) != 0;
}
// The local/driver label appears AFTER locking on. Check the equipped
// weapon on the script thread, not in the raw mouse callback.
static bool playerUnarmed(void) {
  uint64_t ped[4]={}, armed[4]={};
  if (!hornCall(0x6471F11FF69D8A77ULL,NULL,0,ped) || !ped[0]) return false;
  ped[1]=6; // IS_PED_ARMED: firearms and throwables
  return hornCall(0xF5C1568E3496F097ULL,ped,2,armed) && !(armed[0]&255);
}
static bool drivingNow(void);
// In cars the phone reads a short D-pad Up tap. Inject after the
// physical arrow filter, and release even if the phone opens mid-tap.
static atomic_long phoneTapUntil;
static atomic_uint phoneMouseHeld;
static bool vehiclePhone(unsigned edge,long now) {
  if (!(edge & buttonMask(USEPHONE)) || !drivingNow() || menu || phone ||
      phoneContext || onMap() || hostMap || radioActive(now) || gymActive ||
      hot || npcStart || npcHeld || npcPending || !api.input_ext.inject_key)
    return false;
  if (phoneTapUntil) return true;
  bool sent=api.input_ext.inject_key(api.input_ext.ctx,38,true);
  if (sent) phoneTapUntil=now+85;
  diag("vehicle phone tap=%d ctx=%x\n",sent,(unsigned)mapContext);
  return sent;
}
static void releasePhoneTap(long now,bool ready) {
  long until=phoneTapUntil;
  if (until && (!ready || now>=until || phoneContext || !drivingNow()) &&
      api.input_ext.inject_key(api.input_ext.ctx,38,false)) phoneTapUntil=0;
}
static bool vehicleRmb(unsigned b, unsigned edge, long now) {
  if (!(b & buttonMask(CARAIM))) {
    npcStart = 0;
    return false;
  }
  if ((edge & buttonMask(CARAIM)) && drivingNow() && !menu && !phone && !phoneContext &&
      !onMap() && !hostMap && !radioActive(now) && !gymActive && !hot) {
    if (npcPrompt()) npcPending = true;
    else if (npcUnarmed) npcStart = now;
    diag("vehicle RMB unarmed=%d hold=%d\n",npcUnarmed,npcStart!=0);
  }
  return npcStart || npcPending || npcHeld;
}
// Use the paired device for held vehicle prompts and the Inspect R3 edge.
// Release on focus loss or context changes even if the prompt has vanished.
static long inspectRelease;
static void promptPads(long now, bool ready, bool (*send)(unsigned,unsigned,float)) {
  unsigned ctx = mapContext;
  bool vehicle = ready && (ctx & (1u << VEHACCEL)) && !menu && !phone &&
      !phoneContext && !hostMap && !onMap() && !hot && !gymActive && !radioActive(now);
  static long weaponCheck;
  if (!vehicle) {
    npcStart = weaponCheck = 0;
    npcUnarmed = false;
  } else if (now >= weaponCheck) {
    npcUnarmed = playerUnarmed();
    weaponCheck = now + 100;
    if (!npcUnarmed) npcStart = 0;
  }
  rideTick(ready,send);
  bool start = atomic_exchange(&npcPending,false);
  // Do not turn a short right click into a D-pad phone tap.
  long since = npcStart;
  if (since && now - since >= 150 && (previous & buttonMask(CARAIM))) {
    start = true;
    npcStart = 0;
  }
  if (!vehicle) driverClick=false;

  if (npcHeld && (!vehicle || !(previous & buttonMask(CARAIM)))) {
    bool released = send(0x3000,11,0);
    diag("vehicle locals release ctx=%x sent=%d\n",ctx,released);
    npcHeld = false;
    localsCap = 0;
  }
  if (start && vehicle && (previous & buttonMask(CARAIM)) && !npcHeld) {
    // Hold the native Locals button once, never pulse lock-on per frame.
    localsCap = bindingCap(firstBind(CARAIM));
    npcHeld = send(0x3000,7,1);
    if (!npcHeld) localsCap=0;
    diag("vehicle locals down ctx=%x sent=%d cap=%u\n",ctx,(int)npcHeld,(unsigned)localsCap);
  }
  if (!vehicle || (!rideKey && (!(previous & buttonMask(CARAIM)) || (!npcHeld && !npcStart && !npcPending))))
    provokePending = greetPending = false;
  if ((npcHeld || ridePad) && atomic_exchange(&provokePending,false)) {
    bool sent = control("INPUT_INTERACT_LOCKON_NEG",1.f);
    diag("vehicle locals negative sent=%d\n",sent);
  }
  if ((npcHeld || ridePad) && atomic_exchange(&greetPending,false)) {
    bool sent = control("INPUT_INTERACT_LOCKON_POS",1.f);
    diag("vehicle locals positive sent=%d\n",sent);
  }
  if (!ready) zoomExit = ZOOM_FREE;
  bool exit = !(ready && inspectView(ctx) && zoomExit == ZOOM_DRAIN) &&
              atomic_exchange(&inspectPending,false);
  if (inspectRelease && (!ready || now >= inspectRelease || !inspectView(ctx))) {
    send(0x300d,11,0);
    inspectRelease = 0;
  }
  if (exit && ready && inspectView(ctx) && !inspectRelease && !scopeHeld) {
    bool sent = send(0x300d,7,1);
    if (sent) inspectRelease = now + 75;
    else controlId(0x465e9946,1.f);
    diag("inspect exit r3=%d ctx=%x\n",sent,ctx);
  }
}
static void contextualTick(void) {
  bool signal = atomic_exchange(&signalPending,false);
  bool gallery = atomic_exchange(&galleryPending,false);
  unsigned ctx = mapContext;
  bool driving = ctx & (1u << VEHACCEL);
  if (menu || phone || phoneContext || hostMap || onMap() || gymActive ||
      hot || radioActive(milliseconds()) || (!driving && !mapGameplay(ctx))) return;
  if (driving && driverClick && !npcHeld)
    control("INPUT_INTERACT_LOCKON_VEH",1.f);
  if (driving && (signal || hornDown(SIGNALLEFT)))
    control("INPUT_VEH_INDICATOR_LEFT",1.f);
  if (gallery || hornDown(GALLERYKEY)) {
    bool visible=false;
    unsigned id=readPrompt(bindingCap('H'),false,false,&visible);
    if (gallery && !visible && galleryIconAt && milliseconds()-galleryIconAt<120) visible=true;
    if (visible && (!id || id==0x76a273f9)) id=action_id("INPUT_GAME_MENU_EXTRA_OPTION");
    if (id) {
      if (gallery) diag("gallery prompt action=%x ctx=%x\n",id,ctx);
      if(controlId(id,1.f) && gallery) galleryRequest(milliseconds());
    }
  }
}
static bool interactionPair(unsigned picture) {
  return promptMatch(picture, true);
}
// Read hand attachments on the script tick only. The prompt key alone
// cannot distinguish a door kick from throwing a carried object.
static void pollHands(long now) {
  static long last;
  static long equipUntil;
  if (mapContext & (1u << WEAPON_TAB)) equipUntil=now+750;
  if (now < equipUntil) {
    // Do not carry a pre-wheel prompt through an equip transition.
    bottleHand=false;
    weaponEquipped=true;
    last=0;
    return;
  }
  if (now - last < 65) return;
  last = now;
  // Some scripts retain the generic click artwork after a Fire remap.
  unsigned fireCap=bindingCap(primary[FIREKEY]);
  interactionSource=fireCap && promptMatch(fireCap,false) ? fireCap : 109;
  if (!mapGameplay(mapContext) || (mapContext & (1u << VEHACCEL)) ||
      (!propAimHeld && !throwActive && !promptMatch(interactionSource, false))) { bottleHand = weaponEquipped = false; return; }
  uint64_t ped[4] = {}, obj[4] = {};
  if (!hornCall(0x6471F11FF69D8A77ULL, NULL, 0, ped) || !ped[0]) {
    bottleHand = weaponEquipped = false;
    return;
  }
  // A pistol in the hand is not a throwable prop.
  uint64_t weapon[4] = {};
  hornCall(0x650F4A03C4C6F56CULL, ped, 3, weapon);
  bool prop=false;
  const uint64_t queries[]={0xECDA45FE2912BC38ULL,0x562E4C2A72A20A2FULL,0xB0D3D66927F932D5ULL};
  for (int i=0;i<3;i++)
    if (hornCall(queries[i],ped,2,obj) && obj[0] && obj[0]!=weapon[0]) prop=true;
  uint64_t armed[4] = {};
  ped[2] = 6; // Firearms and throwable weapons only.
  bool equipped = weapon[0] || (hornCall(0xF5C1568E3496F097ULL,ped,3,armed) && (armed[0]&255));
  if (equipped != weaponEquipped || prop != bottleHand)
    diag("interaction=hands prop=%d armed=%d weapon_object=%d\n",prop,equipped,weapon[0]!=0);
  weaponEquipped = equipped;
  bottleHand = prop;
}
// The Drop + Throw pair uses the same generic action and key caps as
// Snap gun + Break open. Never send melee while aiming or using a drink.
static bool throwing(unsigned buttons, long now) {
  long used = usedItemAt;
  if ((used && now >= used && now - used < 15000) ||
      (buttons & buttonMask(AIMKEY)))
    return true;
  if (api.input.is_key_down)
    for (unsigned k = 1; k < 124; k++)
      if (binds[AIMKEY][k] && api.input.is_key_down(k))
        return true;
  return false;
}
static atomic_uint itemMouse;
static atomic_int itemAction;
// Only wheel notches need a synthetic release. Buttons follow physical up.
static atomic_long wheelRelease;
static atomic_int aimDX, aimDY;
static bool aimStick, aimLogged;
// Release the synthetic trigger through throwTick and relinquish the mouse.
static bool throwAllowed(void) {
  if (!weaponEquipped && !(mapContext & (1u << WEAPON_TAB))) return true;
  if (throwActive && itemAction == THROWKEY) {
    itemMouse = 0;
    itemHeld = 0;
    wheelRelease = 0;
    itemAction = 0;
  }
  return false;
}
static void throwTick(bool ready, long now, double dt, bool (*send)(unsigned,unsigned,float)) {
  long wheel = wheelRelease;
  bool active = throwActive;
  if (active && (!ready || menu || phoneContext || onMap() || drivingNow() ||
                 (wheel ? now >= wheel : !itemHeld))) {
    send(0x300c,3,0.f);
    diag("interaction=throw release ctx=%x\n",(unsigned)mapContext);
    throwActive = active = false;
  }
  // Consuming the mouse button also consumes its motion. Drive the
  // native look actions with the original per-frame scaling.
  int dx = atomic_exchange(&aimDX,0), dy = atomic_exchange(&aimDY,0);
  if (active && bottleHand && !weaponEquipped) {
    unsigned id = promptAction(interactionSource,false,true);
    if (id) controlId(id,1.f);
    control("INPUT_CONTEXT_RT",1.f);
  }
  bool tracking = active || (ready && propAimHeld && bottleHand && !weaponEquipped);
  if (!tracking) aimLogged = false;
  bool fallback = false;
  float x = 0, y = 0;
  if (tracking && (dx || dy)) {
    float scale = 1.f / fmax(12., 1800. * dt);
    x = fmaxf(-1,fminf(1, dx*scale));
    y = fmaxf(-1,fminf(1, dy*scale));
    bool lr = control("INPUT_LOOK_LR",x);
    bool ud = control("INPUT_LOOK_UD",y);
    fallback = !lr || !ud;
    if (!aimLogged) {
      diag("interaction=throw_motion look_lr=%d look_ud=%d\n",lr,ud);
      aimLogged = true;
    }
    if (lr) x = 0;
    if (ud) y = 0;
  }
  if (fallback || aimStick) {
    send(0x3012,3,x);
    send(0x3013,3,-y);
    aimStick = fallback;
  }
}

// RICO uses the same click picture for door prompts and carried items.
// A second prompt is not, by itself, evidence of a throwable.
// Scrub shares the click picture with doors but runs in a scripted
// activity without the free-roam phone action. Leave those clicks native.
static bool scriptedHands(unsigned ctx) {
  return (ctx & (1u << MINI_ACTION)) && !(ctx & (1u << PHONE_AVAILABLE));
}
static int itemContext(unsigned buttons, long now) {
  unsigned ctx = mapContext;
  if (menu || phone || phoneContext || hostMap || onMap() || hot || gymActive ||
      drivingNow() || inspectView(ctx) || radioActive(now) || !mapGameplay(ctx) ||
      weaponEquipped) return 0;
  // Keep an established prop gesture through the camera's prompt transition.
  if (bottleHand && (propAimHeld || throwActive)) return THROWKEY;
  if (scriptedHands(ctx) || !promptMatch(interactionSource,false)) return 0;
  if (bottleHand) return THROWKEY;
  // A shared aim key or a recently used drink must not turn the door's
  // two prompts into Throw when both hands are now empty.
  if (interactionPair(interactionSource)) return BREAKKEY;
  return throwing(buttons,now) ? THROWKEY : 0;
}
// Some doors show Break Open alone. A dedicated binding can activate
// that prompt without interpreting every generic mouse click as a kick.
static bool singleDoor(unsigned k, unsigned ctx) {
  return !weaponEquipped && !scriptedHands(ctx) && binds[BREAKKEY][k] && !binds[THROWKEY][k] && !binds[AIMKEY][k] && !bottleHand &&
         !menu && !phone && !phoneContext && !hostMap && !onMap() && !hot &&
         !gymActive && !drivingNow() && !inspectView(ctx) && mapGameplay(ctx) &&
         !radioActive(milliseconds()) && promptMatch(interactionSource,false) && !interactionPair(interactionSource);
}
// VK to PengVIn KEY_CAPS, in the same order as RICO's artwork.
static unsigned bindingCap(unsigned k) {
  if (k >= 'A' && k <= 'Z') return 122 + k - 'A';
  if (k >= '0' && k <= '9') return 148 + k - '0';
  if (k >= 112 && k <= 123) return 158 + k - 112;
  if (k >= 96 && k <= 105) return 187 + k - 96;
  static const unsigned char caps[256] = {
    [32]=100,[13]=101,[8]=102,[27]=103,[9]=104,[16]=105,[17]=106,[18]=107,[20]=108,
    [124]=109,[125]=110,[126]=111,[127]=112,[128]=113,
    [38]=116,[40]=117,[37]=118,[39]=119,[129]=120,[130]=121,
    [36]=170,[35]=171,[45]=172,[46]=173,[33]=174,[34]=175,
    [219]=176,[221]=177,[188]=178,[190]=179,[189]=180,[187]=181,
    [186]=182,[222]=183,[191]=184,[220]=185,[192]=186
  };
  return k < sizeof caps ? caps[k] : 0;
}
static void updateDoorCap(long now) {
  if (panelHeld()) { doorCap=0; return; }
  unsigned k = primary[BREAKKEY];
  if (bottleHand && !weaponEquipped) {
    unsigned selected = bindingCap(primary[THROWKEY]);
    doorCap = selected && selected!=interactionSource && itemContext(previous,now)==THROWKEY ? selected : 0;
    return;
  }
  unsigned cap = bindingCap(k);
  doorCap = cap && cap != interactionSource && !weaponEquipped && !bottleHand &&
            (singleDoor(k,mapContext) || itemContext(previous,now) == BREAKKEY) ? cap : 0;
}
static atomic_uint doorKey;
static bool startThrow(unsigned k,long now,bool (*send)(unsigned,unsigned,float)) {
  if (send && !send(0x300c,3,1.f)) return false;
  if (k != 129 && k != 130) itemHeld = k;
  wheelRelease = (k == 129 || k == 130) ? now + 90 : 0;
  throwActive = true;
  diag("interaction=throw key=%u ctx=%x\n",k,(unsigned)mapContext);
  return true;
}
static bool itemPress(unsigned k, unsigned buttons, long now) {
  int action = singleDoor(k,mapContext) ? BREAKKEY : itemContext(buttons,now);
  if (binds[BREAKKEY][k] && action != BREAKKEY)
    diag("break_open skipped key=%u prop=%d prompt=%x ctx=%x\n",k,bottleHand,
         promptAction(interactionSource,false,false),(unsigned)mapContext);
  if (!action) return false;
  // Suppress the original LMB shortcut after a remap, without taking
  // unrelated keys (e.g. the other function's binding) from gameplay.
  if (!binds[action][k]) return binds[FIREKEY][k];
  if (itemHeld || throwActive) return true;
  if (action == BREAKKEY) {
    doorKey = k;
    breakPending = true;
    diag("interaction=break_open key=%u ctx=%x\n",k,(unsigned)mapContext);
  } else {
    if (!startThrow(k,now,pairedEvent)) return false;
  }
  itemAction = action;
  if (action == BREAKKEY && k != 129 && k != 130) itemHeld = k;
  return true;
}
// Only suppress quick equip for a shared draw key during a prop transition.
static void propDrawTick(void) {
  static int shared;
  if (menu || phone || phoneContext || drivingNow() || !mapGameplay(mapContext)) {
    shared=0;
    return;
  }
  if (!shared && !bottleHand) return;
  for (int k=1;k<256;k++) {
    if (!binds[HOLSTERKEY][k] || !binds[QUICKITEMKEY][k]) continue;
    if (k>=124 && k<=130 ? k>128 || !(previous & (1u<<(k-124))) :
        !api.input.is_key_down || !api.input.is_key_down(k)) continue;
    if (!shared) diag("interaction=prop_draw key=%d\n",k);
    shared=k;
    uint64_t args[]={0,action_id("INPUT_QUICK_EQUIP_ITEM"),1},out[4]={};
    hornCall(0xF863094301664992ULL,args,3,out);
    return;
  }
  shared=0;
}

static void propAimTick(bool ready, long now, bool (*send)(unsigned,unsigned,float)) {
  bool aiming = ready && bottleHand && hornDown(AIMKEY) &&
                itemContext(previous,now) == THROWKEY;
  if (aiming != propAimHeld) {
    bool sent = send(0x3009,3,aiming ? 1.f : 0.f);
    diag("interaction=prop_aim held=%d trigger_sent=%d ctx=%x\n",
         aiming,sent,(unsigned)mapContext);
    propAimHeld = aiming;
  }
  if (aiming) control("INPUT_AIM",1.f);
}
static void itemTick(long now) {
  bool tap = atomic_exchange(&breakPending,false);
  if (!tap && !(itemHeld && itemAction == BREAKKEY)) return;
  if (singleDoor(doorKey,mapContext) || itemContext(previous,now) == BREAKKEY)
    control("INPUT_MELEE_ATTACK_HOLD_ON",1.f);
  else
    itemAction = 0;
}
static bool drivingNow(void) { return (mapContext & (1u << VEHACCEL)) != 0; }
// RICO natively processes ordinary mouse bindings. Apply keyboard-only
// overrides on edges as well, without replaying native clicks or wheel ticks.
static atomic_bool mouseOwned[131], mouseCaptured[131];
static bool mouseShortcut(unsigned k, bool down) {
  if (!down) {
    if (!atomic_exchange(&mouseOwned[k],false)) return false;
    dispatchKey(0,k,false,0,0);
    return atomic_exchange(&mouseCaptured[k],false);
  }
  if (menu || phone || phoneContext || pickerPid || binds[PANEL][k]) return false;
  bool map=mapMouseMode() || hostMap || onMap();
  if (map && (binds[MAP_CONFIRM][k] || binds[MAPEXIT][k])) {
    if(k==124 || !mapMouseMode() || legend) return false;
    pendingPin=binds[MAPEXIT][k] ? -1 : (int)k;
    mouseCaptured[k]=mouseOwned[k]=true;
    return true;
  }
  if (map || hot || binds[FOCUSKEY][k] || binds[SCOPEKEY][k] ||
      binds[OPENMAP][k] || binds[VEHSETTINGS][k] || binds[FOOTMENU][k] ||
      binds[PROVOKE][k] || binds[LOCKON_NEG][k] || binds[GREETKEY][k] ||
      binds[LOCKON_POS][k] || binds[BIKEFAST][k] || binds[WHEELIE][k] ||
      binds[MOTOLEAN][k] || binds[TAKEBEER][k] || binds[USEITEM][k] ||
      binds[DIGITKEY][k] || binds[INTERACTKEY][k] || binds[INSPECTKEY][k]) {
    if (radioActive(milliseconds()) && (binds[RADIOPREV][k] || binds[RADIONEXT][k])) return false;
    bool capture=dispatchKey(0,k,true,0,0);
    mouseCaptured[k]=capture;
    mouseOwned[k]=capture || binds[VEHSETTINGS][k] || binds[FOOTMENU][k];
    return capture;
  }
  return false;
}
// The read-only pause tab has Cancel but no Select prompt.
static atomic_long detailsEnd;
static bool detailsScroll(unsigned ctx,unsigned k,long now,bool (*send)(unsigned,unsigned,float)) {
  if (ctx!=0x201d8 || menu || phone || hostMap || onMap() ||
      (!binds[SCROLLUPKEY][k] && !binds[SCROLLDOWNKEY][k])) return false;
  unsigned back=bindingCap(primary[MENUBACKKEY]);
  if (!back || promptAction(back,false,false)!=action_id("INPUT_FRONTEND_CANCEL") ||
      promptAction(bindingCap(primary[FRONTSELECT]),false,false)==action_id("INPUT_FRONTEND_ACCEPT")) return false;
  int step=binds[SCROLLDOWNKEY][k] ? 1 : -1;
  bool sent=send(0x3013,3,step);
  if (sent) detailsEnd=now+110;
  diag("details scroll key=%u step=%d sent=%d\n",k,step,sent);
  return sent;
}
static void detailsRelease(long now,bool (*send)(unsigned,unsigned,float)) {
  long end=detailsEnd;
  if(end && (!now || now>=end || mapContext!=0x201d8) &&
     atomic_compare_exchange_strong(&detailsEnd,&end,0)) send(0x3013,3,0);
}
static bool tvWheel(unsigned b,int wheel) {
  return wheel && b == previous && tvControls(mapContext) && !menu && !phone &&
      !phoneContext && !hostMap && !onMap();
}
static bool mouseRoute(uintptr_t u,uint8_t b,int dx,int dy,int wheel) {
  if (pickerPid)
    return true;
  contextPoll(b, wheel);
  // The profile assigns wheel ticks to both vertical and horizontal menu actions.
  if (tvWheel(b,wheel)) {
    diag("tv wheel suppressed delta=%d ctx=%x\n",wheel,(unsigned)mapContext);
    return true;
  }
  if(wheel && b==previous && detailsScroll(mapContext,wheel>0?129:130,milliseconds(),pairedEvent)) return true;
  mapPointerOwner(mapMouseMode() && api.input.window_focused &&
                  api.input.window_focused());
  if (!freePointer)
    sampleFreePointer(&dx, &dy, false);
  unsigned before = atomic_exchange(&previous, b), edge = b & ~before;
  bool switching=false;
  for(unsigned j=0;j<5;j++) {
    unsigned bit=1u<<j;
    if((before^b)&bit) switching |= panelEdge(124+j,(b&bit)!=0);
    else if((b&bit) && panelOwner==124+j) switching=true;
  }
  if(wheel) {
    unsigned w=wheel>0?129:130;
    if(panelEdge(w,true)) {panelEdge(w,false);switching=true;}
  }
  if(tvMouse(before,b) || switching) return true;
  bool ride=false;
  for(unsigned j=0;j<5;j++) {
    unsigned bit=1u<<j;
    if((before^b)&bit) ride |= rideEdge(124+j,(b&bit)!=0);
    else if((b&bit) && rideKey==124+j) ride=true;
  }
  if(wheel) {
    unsigned w=wheel>0?129:130;
    if(rideEdge(w,true)) {rideEdge(w,false);ride=true;}
  }
  if(ride) return true;
  bool photo=false;
  for(unsigned j=0;j<5;j++) {
    unsigned bit=1u<<j;
    if((before^b)&bit) photo |= photoKey(124+j,(b&bit)!=0);
    else if((b&bit) && photoKeys[124+j]) photo=true;
  }
  if(wheel) {
    unsigned w=wheel>0?129:130;
    if(photoKey(w,true)) {photoKey(w,false);photo=true;}
  }
  if (photo && !(edge & buttonMask(PHONEBACK))) return true;
  bool routed=false;
  for(unsigned j=0;j<5;j++) {
    unsigned bit=1u<<j;
    if ((before^b)&bit) routed |= mouseShortcut(124+j,(b&bit)!=0);
  }
  if (wheel) {
    unsigned k=wheel>0 ? 129 : 130;
    routed |= mouseShortcut(k,true);
    mouseShortcut(k,false);
  }
  if (routed || drainZoom(b)) return true;
  if (menu && !edit && !searching) {
    // LMB and wheel remain available to operate the editor.
    for(unsigned j=1;j<5;j++)
      if ((edge & (1u<<j)) && binds[PANEL][124+j])
        return dispatchKey(0,124+j,true,0,0);
  }
  if (!menu && phone && touchEnabled && !phoneContext && (b & buttonMask(PHONEBACK))) return true;
  if (mapClickHeld && !mapMouseMode() && !(b & mapClickHeld)) {
    mapClickHeld=0;
    dragDistance=0;
  }
  if (!menu && !phone && !phoneContext && !onMap() && !hostMap &&
      milliseconds()<phoneBackGuard && (b & buttonMask(PHONEBACK))) return true;
  if (phoneMouseHeld) {
    if (b & phoneMouseHeld) return true;
    phoneMouseHeld=0;
  }
  if (driverClick && !menu && !phone && !phoneContext) {
    if (!(b & buttonMask(FIREKEY))) driverClick=false;
    return true;
  }
  if (vehiclePhone(edge,milliseconds())) {
    phoneMouseHeld=edge & buttonMask(USEPHONE);
    return true;
  }
  if (vehicleRmb(b,edge,milliseconds())) return true;
  // A passenger's interaction button must never route through D-pad Up.
  if (drivingNow() && npcUnarmed && !menu && !phone && !phoneContext &&
      !onMap() && !hostMap && !radioActive(milliseconds()) &&
      (edge & buttonMask(FIREKEY)) && (!rideScreen() && npcPrompt())) {
    driverClick=true;
    diag("vehicle interaction driver ctx=%x\n",(unsigned)mapContext);
    return true;
  }
  if (itemMouse) {
    if (!(b & itemMouse)) {
      if (itemHeld>=124 && itemHeld<=128) itemHeld = 0;
      itemMouse = 0;
    } else if (throwActive) {
      atomic_fetch_add(&aimDX,dx);
      atomic_fetch_add(&aimDY,dy);
    }
    return true;
  }
  long radioNow = milliseconds();
  bool camera = cameraView(mapContext);
  int filter=0;
  for (int i=0;i<5;i++) {
    unsigned k=124+i, bit=1u<<i;
    if (phoneHeld[k] && !(b&bit)) phoneKey(k,false);
    if (camera && (edge&bit) && (binds[CAMIN][k] || binds[CAMOUT][k]) &&
        phoneKey(k,true)) return true;
  }
  if (camera) {
    unsigned w=wheel>0 ? 129 : 130;
    if (wheel && (binds[CAMIN][w] || binds[CAMOUT][w])) {
      phoneKey(w,true);
      phoneKey(w,false);
      return true;
    }
    if ((wheel && binds[FILTERNEXT][w]) || (edge & buttonMask(FILTERNEXT))) filter=1;
    if ((wheel && binds[FILTERPREV][w]) || (edge & buttonMask(FILTERPREV))) filter=-1;
  }
  filterPoll(camera,filter,radioNow,pairedEvent);
  if (filter) return true;
  if (!menu && !phone && !phoneContext && !onMap() && !hostMap &&
      !radioActive(radioNow) && !gymActive && !hot) {
    if (drivingNow() && (edge & buttonMask(SIGNALLEFT))) signalPending=true;
    if ((edge & buttonMask(GALLERYKEY)) && promptAction(129,false,false)) {
      galleryPending=true;
      return true;
    }
  }
  bool radioClick = radioClicks(radioNow, b, edge);
  if (radioScroll(radioNow, wheel) || radioClick)
    return true;
  if (!menu && wheel) {
    unsigned w = wheel > 0 ? 129 : 130;
    if ((binds[FIREKEY][w] || binds[THROWKEY][w] || binds[BREAKKEY][w]) && itemPress(w,b,radioNow)) return true;
    if (relay[w] || binds[PANEL][w] ||
        (gymActive && (binds[PUSH][w] || binds[LIFT][w]))) {
      key(0, w, true, 0, 0);
      key(0, w, false, 0, 0);
      return true;
    }
  }
  for (int j = 0; j < 5; j++) {
    unsigned bit = 1u << j;
    if (!(b & bit) && forwarded[124 + j])
      forwardAlt(124 + j, false);
    if (!menu && (edge & bit) && forwardAlt(124 + j, true)) {
      edge &= ~bit;
    }
    if (forwarded[124 + j])
      b &= ~bit;
    if (!menu && (edge & bit) && (binds[PANEL][124 + j]))
      return key(0, 124 + j, true, 0, 0);
  }
  if (menu) {
    pthread_mutex_lock(&lock);
    pointer(dx, dy, edge, wheel);
    pthread_mutex_unlock(&lock);
    return true;
  }
  if (mapMouseMode() && !mapGameplay(mapContext)) {
    // Consume idle polls too. PengVIn uses the previous poll's consumption
    // to decide whether to feed the next raw counts into its map stick.
    sampleFreePointer(&dx, &dy, (edge & 1) || wheel);
    if (legend && !(mapContext & (1u<<MAPOK))) return b==before && !wheel;
    if (legend && (edge&1)) legend=false;
    steering = false;
    mx = 0;
    // Distinguish a waypoint click from a drag before sending accept.

    int confirm = firstBind(MAP_CONFIRM);
    if (edge & 1) { dragDistance = 0; mapClickHeld=1; }
    if (b & 1)
      dragDistance += abs(dx) + abs(dy);
    mapMotion(dx, dy, (b & 1) && dragDistance > 4, wheel);
    if ((binds[MAPEXIT][124] || (binds[MAP_CONFIRM][124] && confirm > 0)) &&
        ((before | b) & 1)) {
      if ((before & 1) && !(b & 1) && mapClickHeld) {
        if (dragDistance<=4) pendingPin=binds[MAPEXIT][124] ? -1 : confirm;
        diag("map click drag=%d confirm=%d ctx=%x\n",dragDistance,confirm,(unsigned)mapContext);
        mapClickHeld=0;
      }
      return true;
    }
    return wheel || b == before || dx || dy;
  }
  if (phoneContext && (edge & 1)) diag("phone tap touch=%d view=%d\n",touchEnabled,phone);
  if (!touchEnabled && phoneContext) {
    for (unsigned j=0;j<5;j++)
      if (edge & (1u<<j)) phoneKey(124+j,true);
    if (wheel) {
      unsigned k=wheel>0 ? 129 : 130;
      phoneKey(k,true);
      phoneKey(k,false);
    }
    return true;
  }
  if (phoneContext && touchEnabled && !phone && (b & buttonMask(PHONEBACK))) {
    // A loading screen can have phone controls before its surface exists.
    phoneBackGuard=milliseconds()+350;
    return true;
  }
  if (phoneContext && phone && touchEnabled) {
    unsigned back = buttonMask(PHONEBACK);
    if ((edge & back) || (wheel && binds[PHONEBACK][wheel > 0 ? 129 : 130])) {
      click = 27;
      return true;
    }
    b &= ~back;
    edge &= ~back;
    if (touch) {
      int k = finger(dx, dy, step, b & 1, edge & 1, wheel, !(b&1) && (before&1) && phoneForm());
      if (k) {
        if ((before&1) && !(b&1)) diag("phone touch release gesture=%d\n",k);
        click = k;
      }
    } else {
      if (edge & 1)
        click = 13;
      else if (wheel)
        click = wheel > 0 ? 38 : 40;
      mx += dx;
      my += dy;
    }
    return true;
  }
  if (gymActive) {
    steering = false;
    mx = 0;
    unsigned tap = buttonMask(PUSH) | buttonMask(LIFT);
    liftMouse((weightMode && ((b & buttonMask(GRIP)) || keyGrip) ? 2 : 0) | (b & tap ? 1 : 0),
              edge & tap ? 1 : 0, dy);
    cardioMove(dx, dy);
    return true;
  }
  if (inspectView(mapContext)) return false;
  for (unsigned j=0; j<5; j++) {
    unsigned bit=1u<<j, k=124+j;
    if ((edge & bit) && (binds[FIREKEY][k] || binds[THROWKEY][k] || binds[BREAKKEY][k]) &&
        itemPress(k,b,radioNow)) {
      itemMouse = bit;
      if (throwActive) {
        atomic_fetch_add(&aimDX,dx);
        atomic_fetch_add(&aimDY,dy);
      }
      return true;
    }
  }
  // Do not pass the same aim press to focus-camera and lock-on as well.
  if (bottleHand && (b & buttonMask(AIMKEY)) && itemContext(b,radioNow)==THROWKEY) {
    atomic_fetch_add(&aimDX,dx);
    atomic_fetch_add(&aimDY,dy);
    return true;
  }
  steering = drivingNow() && (keySteer || (b & buttonMask(STEER)));
  if (steering)
    mx += dx;
  else
    mx = 0;
  return steering;
}
static bool vehicleFocusHeld(unsigned b) {
  // PengVIn consumes individual polls. A held Focus button leaking through
  // after its captured edge can trigger the profile's native toggle again.
  if ((mapContext & (1u<<VEHACCEL)))
    for (unsigned j=0;j<5;j++)
      if ((b & (1u<<j)) && mouseCaptured[124+j] && shortcutHeld[124+j] &&
          binds[FOCUSKEY][124+j]) return true;
  return false;
}
static bool mouse(uintptr_t u,uint8_t b,int dx,int dy,int wheel) {
#ifdef NI_DEBUG
  unsigned changed=previous^b;
#endif
  bool captured=mouseRoute(u,b,dx,dy,wheel);
  captured |= vehicleFocusHeld(b);
#ifdef NI_DEBUG
  for(unsigned j=0;j<5;j++) if(changed&(1u<<j)) traceEdge(124+j,(b&(1u<<j))!=0,captured);
  if(wheel) traceEdge(wheel>0?129:130,true,captured);
#endif
  return captured;
}
static bool sendkey(int k, bool down) {
  return api.input_ext.inject_key(api.input_ext.ctx, k, down);
}
static void change(int *old, int next) {
  if (*old == next)
    return;
  if (*old && !sendkey(*old, false))
    return;
  *old = next && sendkey(next, true) ? next : 0;
}
// RICO maps Focus to a simultaneous LS + RS click. Release both before
// accepting the next press, even if the key was tapped between ticks.
typedef bool (*FocusSend)(unsigned,unsigned,float);
static long focusUntil;
// Focus needs RS, which also operates aim zoom and scopes on foot.
// Disable only those actions each frame until the simulated click ends.
static unsigned focusGuard(void) {
  // In a vehicle LS also sounds the horn. Preserve a real horn press.
  if (mapContext & (1u<<VEHACCEL)) {
    if (hornDown(HORNKEY)) return 0;
    uint64_t horn[]={0,action_id("INPUT_VEH_HORN"),1},result[4]={};
    return hornCall(0xF863094301664992ULL,horn,3,result) ? 4 : 0;
  }
  if (scopeHeld) return 0;
  uint64_t args[]={0,action_id("INPUT_ACCURATE_AIM"),1},out[4]={};
  unsigned mask=hornCall(0xF863094301664992ULL,args,3,out);
  args[1]=action_id("INPUT_TOGGLE_WEAPON_SCOPE");
  if (hornCall(0xF863094301664992ULL,args,3,out)) mask|=2;
  return mask;
}
static void focusTick(long now, bool cancel, FocusSend send) {
  if (cancel) focusPending=false;
  if (focusUntil) {
    if (!cancel) focusGuard();
    if (cancel || now>=focusUntil) {
      if (!scopeHeld) send(0x300d,11,0);
      send(0x300a,11,0);
      focusUntil=0;
    }
    return;
  }
  if (cancel || !atomic_exchange(&focusPending,false)) return;
  unsigned guard=focusGuard();
  (void)guard;
  bool left=send(0x300a,7,1);
  bool right=left && (scopeHeld || send(0x300d,7,1));
  if (right) focusUntil=now+65;
  else if (left) send(0x300a,11,0);
  diag("focus chord left=%d right=%d ctx=%x guard=%u scopeHeld=%d\n",left,right,(unsigned)mapContext,guard,(int)scopeHeld);
}
static void releaseTouch(void) {
  if (held) pairedEvent(held,11,0);
  held=0;
}
static unsigned touchPad(int k) {
  switch(k) {
    case 27: return 0x3005;
    case 13: return 0x3006;
    case 38: return 0x3000;
    case 39: return 0x3001;
    case 40: return 0x3002;
    case 37: return 0x3003;
    default: return 0;
  }
}
static void reset(void) {
  releasePhoneTap(0,false);
  phoneMouseHeld=0;
  driverClick=false;
  propAimTick(false,0,pairedEvent);
  throwTick(false,0,0,pairedEvent);
  detailsRelease(0,pairedEvent);
  tvDownHeld=tvDownEdge=false;
  adjustOwner=bagDoorHeld=0; bagDoorTap=false;
  galleryPadTick(false,pairedEvent);
  galleryIconAt=0;
  tvTick(false,pairedEvent);
  panelTick(0,false,pairedEvent);
  photoTick(0,false,pairedEvent);
  for(int i=0;i<256;i++) photoKeys[i]=0;
  promptPads(0,false,pairedEvent);
  signalPending = galleryPending = false;
  focusTick(0,true,pairedEvent);
  releaseBike();
  pedalBike=motorcycle=false;
  filterPoll(false,0,0,pairedEvent);
  itemHeld = itemAction = 0;
  itemMouse = 0;
  breakPending = false;
  usedItemAt = beerUntil = beerHeld = 0;
  bottleHand = weaponEquipped = false;
  for (unsigned i=1;i<256;i++) if(shopRelay[i]) arrowRelay(i,false);

  hornRestore();
  if (atomic_exchange(&scopeHeld, 0))
    pairedEvent(0x300d, 11, 0.f);
  phoneContext = false;
  for (int i = 1; i < 256; i++)
    if (phoneHeld[i])
      phoneKey(i, false);
  mapPointerOwner(false);
  requested = 0;
  directMapRequest=0;
  for (unsigned i=0;i<256;i++) suppressedKey[i]=false;
  for (unsigned i=124;i<=130;i++) mouseOwned[i]=mouseCaptured[i]=false;
  radioOwned = 0;
  footStart = nextUntil = previousUntil = 0;
  settingsStart = 0;
  for (int i = 0; i < 256; i++)
    previousOwned[i] = mapBlocked[i] = shortcutHeld[i] = false;
  digitPending = false;
  for (int i = 1; i < 256; i++)
    if (forwarded[i])
      forwardAlt(i, false);
  keyGrip = keySteer = false;
  dropGrip();
  gymActive = false;
  for (int j = 0; j < 256; j++)
    if (locationHeld[j])
      mapKey(j, false);
  pendingPin = 0;
  if (mapHeld) pairedEvent(mapHeld,11,0);
  mapHeld=mapClickHeld=0;
  linger = 0;
  change(&turn, 0);
  releaseTouch();
  steering = phone = menu = false;
  previous = mx = my = click = 0;
  watch(false);
  gap = left = 0;
  steer(false, 0, 0.5f);
}
#ifdef NI_DEBUG
#include "input_audit.h"
#endif
static void tick(uintptr_t u, uint32_t frame, double dt, bool ready) {
  if (!api.input.window_focused()) {
    reset();
    return;
  }
  static long nextStatus;
  static unsigned lastStatus;
  long statusTime = milliseconds();
  detailsRelease(statusTime,pairedEvent);
  releasePhoneTap(statusTime,ready);
  if (ready) {
    if (filterPad || filterQueue) filterPoll(cameraView(mapContext),0,statusTime,pairedEvent);
    if (phoneContext || phone) phoneBackGuard=statusTime+350;
    if (onMap() || hostMap || (mapContext & (1u<<MAPOK)) || npcHeld || npcStart || npcPending || driverClick || rideKey || ridePad)
      phoneGuard=statusTime+350;
    if (statusTime<phoneGuard && !phoneContext && !phone && !hornDown(USEPHONE)) {
      const char *ids[]={"INPUT_PHONE","INPUT_PHONE_CAMERA","INPUT_PHONE_CAMERA_TAP"};
      for (unsigned i=0;i<3;i++) {
        uint64_t args[]={0,action_id(ids[i]),1},out[4]={};
        hornCall(0xF863094301664992ULL,args,3,out);
      }
    }
  }
#ifdef NI_DEBUG
  auditTick(statusTime,ready);
#endif
  if (ready) { pollHands(statusTime); propDrawTick(); }
  bool allowThrow = ready && throwAllowed();
  throwTick(allowThrow,statusTime,dt,pairedEvent);
  if (!allowThrow) propAimTick(false,statusTime,pairedEvent);
  bagDoorTick(ready);
  galleryPadTick(ready,pairedEvent);
  tvTick(ready,pairedEvent);
  panelTick(statusTime,ready,pairedEvent);
  photoTick(statusTime,ready,pairedEvent);
  promptPads(statusTime,ready,pairedEvent);
  focusTick(statusTime,!ready || menu || phone || onMap(),pairedEvent);
  if (statusTime >= nextStatus) {
    unsigned state = (phoneContext | (gymActive << 1) | (onMap() << 2) |
                      (steering << 3) | (hot << 4) | (radioActive(statusTime) << 5) |
                      (touchEnabled << 6) | (cursorMode << 7) | (ready << 8) |
                      (!!(mapContext & (1u << VEHACCEL)) << 9));
    if (state != lastStatus)
      diag("ctx=%x phone=%d gym=%d map=%d steer=%d lockpick=%d radio=%d touch=%d cursor=%d ready=%d vehicle=%d\n",
           (unsigned)mapContext, phoneContext, gymActive, onMap(), steering, hot,
           radioActive(statusTime), touchEnabled, cursorMode, ready, !!(state & 512));
    lastStatus = state;
    nextStatus = statusTime + 250;
  }
  if (!shopMenu(mapContext)) {
    for (unsigned i=1;i<256;i++) if(shopRelay[i]) arrowRelay(i,false);
  }
  pollPicker();
  if (touch) {
    bool seeing = watch(touchEnabled && phoneContext);
    if (phone != seeing) {
      diag("phone touch view=%d context=%d\n",seeing,phoneContext);
      click = mx = my = 0;
      phone = seeing;
    }
    if (phone && touchEnabled && !menu) {
      int keycode = finger(0, 0, step, !photoKeys[124] && (previous & 1 & ~buttonMask(PHONEBACK)), false, 0, !(previous&1) && phoneForm());
      if (keycode)
        click = keycode;
    }
  }
  bool mapLive=(mapContext & (1u<<MAPOK)) && !menu && !phone;
  if (!mapLive && mapGameplay(mapContext)) {
    mapClickHeld=0;
    legend=false;
  }
  if (mapHeld && ((pinTime -= dt) <= 0 || !mapLive)) {
    pairedEvent(mapHeld,11,0);
    mapHeld=0;
  }
  int pin = atomic_exchange(&pendingPin, 0);
  if (pin && mapLive && !mapHeld) {
    unsigned button=pin<0 ? 0x3005 : 0x3006;
    if (pairedEvent(button,7,1)) mapHeld=button;
    diag("map destination pad=%d ctx=%x\n",mapHeld,(unsigned)mapContext);
    pinTime = .06;
  }
  if (ready)
    mapRetry(milliseconds());
  if (ready) {
    long now = milliseconds();
    bikePoll(now);
    contextualTick();

    updateDoorCap(now);
    if (allowThrow) propAimTick(true,now,pairedEvent);
    itemTick(now);
    static unsigned lastDrive;
    unsigned drive = (mapContext & (1u << VEHACCEL)) ?
        (1 | (cycling(mapContext) << 1) | (hornDown(FORWARD) << 2) |
         (hornDown(HORNKEY) << 3) | (hornDown(BOOSTKEY) << 4)) : 0;
    if (drive != lastDrive && ((drive | lastDrive) & 24))
      diag("drive ctx=%x cycle=%d throttle=%d horn=%d boost=%d\n", (unsigned)mapContext,
           !!(drive & 2), !!(drive & 4), !!(drive & 8), !!(drive & 16));
    lastDrive = drive;
    if (!cycling(mapContext) && !motorcycle) hornTick();
    else if (hornState.vehicle[0]) hornRestore();
    if ((beerHeld || now < beerUntil) && !menu && !phone && mapGameplay(mapContext)) {
      controlId(0x7e29e406, 1.f);
      uint64_t args[] = {0, action_id("INPUT_SWITCH_CAMERA"), 1}, out[4] = {};
      hornCall(0xF863094301664992ULL, args, 3, out);
    }
  }
  if (ready && atomic_exchange(&digitPending, false) && !menu &&
      keypadContext(mapContext)) {
    control("INPUT_CONTEXT", 1.f);
    control("INPUT_MINIGAME_ACTION", 1.f);
  }
  liftTick(dt);
  long now = milliseconds();
  if (now < previousUntil && radioActive(now))
    controlId(0xb8cf12de, 1.f);
  if (now < nextUntil && radioActive(now))
    control("INPUT_HUD_QUICK_SELECT_AUDIO_SELECTION_NEXT", 1.f);
  int axis = radioAxis;
  if (axis && !menu && !phone)
    controlId(axis > 0 ? 0x69cf4b1f : 0x7e8db55c, 1.f);
  if (hot && !menu && !phone && ringMask) {
    float x, y;
    ringAxes(ringMask, &x, &y);
    controlId(0xf742c141, x);
    controlId(0xd155cccb, y);
  }
  bool nav = phone && phoneContext && touchEnabled && !menu;
  int dir =
      steer(!nav && steering, nav ? 0 : atomic_exchange(&mx, 0), level * 0.1f);
  change(&turn, dir < 0   ? firstBind(LEFTKEY)
                : dir > 0 ? firstBind(RIGHTKEY)
                          : 0);
  if (!nav) {
    adjustOwner=0;
    releaseTouch();
    left = gap = 0;
    return;
  }
  if (held) {
    left -= dt;
    if (left <= 0) {
      releaseTouch();
      gap = 0.05;
    }
    return;
  }
  if ((gap -= dt) > 0)
    return;
  adjustRepeat(now);
  int k = atomic_exchange(&click, 0);
  int x = mx, y = my;
  if (!k && (abs(x) >= step || abs(y) >= step)) {
    k = abs(x) > abs(y) ? (x < 0 ? 37 : 39) : (y < 0 ? 38 : 40);
    mx = my = 0;
  }
  if (k) {
    unsigned pad=touchPad(k);
    if (pad && pairedEvent(pad,7,1)) held=pad;
    diag("phone gesture pad=%u sent=%d ctx=%x\n",pad,held!=0,(unsigned)mapContext);
    left = 0.05;
  }
}
static void stop(uintptr_t u) {
  meterEnd();
  stopPicker();
  reset();
  detach();
  diag("shutdown complete\n");
  diagClose();
}
bool pengvin_mod_entry(const pengvin_host_api_t *host,
                       pengvin_mod_callbacks_t *cb) {
  if (!host || !cb || host->abi_version != 1 ||
      host->size < offsetof(pengvin_host_api_t, http) + sizeof api.http ||
      !host->input_ext.inject_key || !host->input.window_focused ||
      !host->toast)
    return false;
  memset(&api, 0, sizeof api);
  memcpy(&api, host, host->size < sizeof api ? host->size : sizeof api);
  diagOpen();
  loadprofile();
  snapshot();
#ifdef NI_DEBUG
  static const char build[]="Native Input 2.6.3 Test Build 20 R2 / Input Audit";
#else
  static const char build[]="Native Input 2.6.3";
#endif
  diag("build=%s\n",build);
  diag("profile=%s rows=%d actions=%d safe=%d mismatch=%d\n",
       !savedRows ? "missing" : strstr(path, "/keys.txt") ? "legacy" : "native",
       savedRows, count, safe, profileMismatch());
  diag("native throw: aim=%d fire=%d throw=%d break=%d\n",
       primary[AIMKEY],primary[FIREKEY],primary[THROWKEY],primary[BREAKKEY]);
  diag("bindings: horn_boost_overlap=%d steering_mouse4=%d phone_middle=%d\n",
       primary[HORNKEY] && binds[BOOSTKEY][primary[HORNKEY]], binds[STEER][127],
       binds[USEPHONE][126]);
  if (!savedRows || profileMismatch()) {
    if (!savedRows) binds[PANEL][0x71] = true;
    else strcpy(info, "RICO profile mismatch. Select the Native Input file in PengVIn and restart.");
    api.toast(api.ctx, (pengvin_utf8_t){(const uint8_t *)info, strlen(info)}, 10000);
  }
  for (int i = 0; i < 4; i++)
    snprintf(cue[i], 24, "%s",
             primary[dirs[i]] ? label(primary[dirs[i]]) : "-");
  touch = install_phone();
  bool mapInstalled = install_map();
  bool ringInstalled = api.title_base && installRingPrompt();
  diag("hooks phone=%d map=%d ring=%d native_api=%d\n",
       touch, mapInstalled, ringInstalled, !!api.natives.invoke);
  *cb = (pengvin_mod_callbacks_t){.size = sizeof *cb,
                                  .overlay = overlay,
                                  .on_key = key,
                                  .on_mouse = mouse,
                                  .tick = tick,
                                  .shutdown = stop};
  return true;
}
