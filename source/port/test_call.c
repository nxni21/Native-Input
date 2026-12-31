#include "input.c"
#include <assert.h>

static bool navigating;
static uint8_t interiorLock;
static bool interiorRead(uintptr_t addr,uint8_t *out,size_t n) {
  uintptr_t mgr=0x1000;
  const uint8_t sig[]={0x56,0x57,0x53,0x48,0x83,0xec,0x20,0x48};
  if(addr==1+0x74fc260 && n==sizeof mgr) memcpy(out,&mgr,n);
  else if(addr==mgr+0x486 && n==1) *out=interiorLock;
  else if(addr==1+0x22da980 && n==sizeof sig) memcpy(out,sig,n);
  else return false;
  return true;
}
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
static uint32_t prompts[3][22];
static bool readDoor(uintptr_t addr, uint8_t *out, size_t len) {
  uint64_t value;
  switch (addr) {
  case 1 + 0x7bc5dd8: value = 0x1000; break;
  case 0x1000: value = 0x2000; break;
  case 0x1008: value = 0x58; break;
  case 0x100c: value = 3; break;
  case 0x2000: case 0x2058: case 0x20b0:
    memcpy(out, prompts[(addr-0x2000)/0x58], len);
    return true;
  default: return false;
  }
  memcpy(out, &value, len);
  return true;
}
static bool readIcon(uintptr_t a,uint8_t *out,size_t n) {
  memcpy(out,(void *)a,n);
  return true;
}
static uintptr_t __attribute__((ms_abi))
captureIcon(uintptr_t a,uintptr_t b,uintptr_t c,uintptr_t d,uintptr_t e,uintptr_t arg) {
  IconString *node=(IconString *)((IconValue *)arg)->node;
  return !strcmp((char *)node->text,(char *)a);
}
static void expectIcon(const char *input,const char *expected) {
  IconString node={.text=(uintptr_t)input,.length=strlen(input)};
  IconValue value={.node=(uintptr_t)&node};
  api.memory.read=readIcon;
  originalDefinition=(uintptr_t)captureIcon;
  assert(ringDefinition((uintptr_t)expected,0,0,0,0,(uintptr_t)&value));
  originalDefinition=0;
  api.memory.read=readDoor;
}
static bool phoneUp;
static bool phoneInject(uintptr_t u,uint8_t k,bool down) {
  assert(k==38 && down!=phoneUp);
  phoneUp=down;
  return true;
}
static int direction;
static bool shopInject(uintptr_t u, uint8_t k, bool down) {
  assert(k == 'A' || k == 'W' || k == 'S' || k==160 || k==162);
  direction = down ? k : 0;
  return true;
}
static unsigned cameraButton;
static bool cameraEvent(unsigned pad, unsigned kind, float value) {
  if (kind==7) {
    assert(!cameraButton && value==1);
    cameraButton=pad;
  } else {
    assert(kind==11 && pad==cameraButton && value==0);
    cameraButton=0;
  }
  return true;
}
static int rideType;
static bool armed;
static bool vehicleNative(uint64_t id,const uint64_t *args,size_t n,uint64_t *out,size_t size) {
  switch(id) {
  case 0xF5C1568E3496F097ULL:
    assert(n==2 && args[0]==1 && args[1]==6);
    out[0]=armed;
    break;
  case 0x6471F11FF69D8A77ULL: out[0]=1; break;
  case 0xE5D157829F6B52FEULL: out[0]=2; break;
  case 0x3893EDB145357016ULL:
    assert(n==3 && args[0]==2 && args[2]==action_id("pedal_l"));
    out[0]=rideType==1 ? 5 : UINT32_MAX;
    break;
  case 0x6DEF2C9A2589560CULL:
    assert(n==2 && args[0]==2 && rideType!=1);
    out[0]=rideType==2 ? 0x10D323D555AC74DBULL : 0x12345678ULL;
    break;
  case 0xDEDA33888CCE42E0ULL:
    assert(n==1 && args[0]==0x12345678ULL);
    out[0]=rideType==3;
    break;
  default: assert(0);
  }
  return true;
}
static int focusMask, presses;
static bool chord(unsigned source,unsigned kind,float value) {
  assert(source==0x300a || source==0x300d);
  int bit=source==0x300a ? 1 : 2;
  if (kind==7) {
    assert(!(focusMask&bit) && value==1);
    focusMask|=bit;
    if (focusMask==3) presses++;
  } else {
    assert(kind==11 && value==0 && (focusMask&bit));
    focusMask&=~bit;
  }
  return true;
}
static unsigned sentIds[4], sentCount;
static int throwReleases;
static float lookX,lookY;
static bool throwEvent(unsigned source,unsigned kind,float value) {
  assert(kind==3);
  if (source==0x300c) { assert(value==0); throwReleases++; }
  else if (source==0x3012) lookX=value;
  else { assert(source==0x3013); lookY=value; }
  return true;
}
static int aimEdges;
static bool aimEvent(unsigned source,unsigned kind,float value) {
  assert(source==0x3009 && kind==3 && value==(aimEdges%2 ? 0.f : 1.f));
  aimEdges++;
  return true;
}
static unsigned guardCalls,hornGuards;
static bool pressingHorn(uint8_t k) { return k=='G'; }
static bool guardNative(uint64_t id,const uint64_t *args,size_t n,uint64_t *out,size_t size) {
  assert(id==0xF863094301664992ULL && n==3 && !args[0] && args[2]==1);
  if (mapContext & (1u<<VEHACCEL)) {
    assert(args[1]==action_id("INPUT_VEH_HORN"));
    hornGuards++;
    return true;
  }
  assert(args[1]==action_id(guardCalls%2 ? "INPUT_TOGGLE_WEAPON_SCOPE" : "INPUT_ACCURATE_AIM"));
  guardCalls++;
  return true;
}
static bool actionNative(uint64_t id,const uint64_t *args,size_t n,uint64_t *out,size_t size) {
  assert(id==0x045C4FA1175DA798ULL && n==3 && sentCount<4);
  sentIds[sentCount++]=args[1];
  return true;
}
static bool lookNative(uint64_t id,const uint64_t *args,size_t n,uint64_t *out,size_t size) {
  assert(id==0x045C4FA1175DA798ULL && n==3);
  if (args[1]==0x76a273f9 || args[1]==action_id("INPUT_CONTEXT_RT")) return true;
  assert(args[1]==action_id("INPUT_LOOK_LR") || args[1]==action_id("INPUT_LOOK_UD"));
  uint32_t bits=args[2];
  memcpy(args[1]==action_id("INPUT_LOOK_LR") ? &lookX : &lookY,&bits,4);
  return true;
}
static int quickBlocks;
static bool drawDown(uint8_t key) { return key=='U'; }
static bool drawNative(uint64_t id,const uint64_t *args,size_t n,uint64_t *out,size_t size) {
  assert(id==0xF863094301664992ULL && n==3 && args[1]==action_id("INPUT_QUICK_EQUIP_ITEM"));
  quickBlocks++;
  return true;
}
int main(void) {
  binds[CARAIM][125]=binds[INSPECTHOLD][124]=true;
  assert(touchPad(27)==0x3005 && touchPad(13)==0x3006);
  assert(touchPad(39)==0x3001 && !touchPad(0));
  assert(cameraView(0x3de01f9) && !cameraView(0x3fe01f9));
  assert(!cameraView(0x3ca01f9));
  filterPoll(true,1,100,cameraEvent);
  assert(cameraButton==0x3003);
  filterPoll(true,-1,155,cameraEvent);
  assert(!cameraButton);
  filterPoll(true,0,180,cameraEvent);
  assert(cameraButton==0x3001);
  filterPoll(false,0,181,cameraEvent);
  assert(!cameraButton && !filterQueue);
  api.memory.read = readPhone;
  binds[FOCUSKEY][20]=true;
  mapContext=0x1e420821;
  api.input_ext.inject_key=phoneInject;
  binds[USEPHONE][126]=true;
  assert(vehiclePhone(4,100) && phoneUp);
  assert(!vehiclePhone(0,110));
  releasePhoneTap(140,true);
  assert(phoneUp);
  releasePhoneTap(190,true);
  assert(!phoneUp);
  assert(vehiclePhone(4,200));
  releasePhoneTap(210,false);
  assert(!phoneUp);
  binds[USEPHONE][126]=false;
  api.input_ext.inject_key=NULL;
  for(int i=1;i<=2;i++) {
    assert(gameplayKey(20,true,0));
    focusTick(i*100,false,chord);
    assert(focusMask==3 && gameplayKey(20,true,1));
    focusTick(i*100+30,false,chord);
    assert(focusMask==3 && gameplayKey(20,false,0));
    focusTick(i*100+70,false,chord);
    assert(!focusMask && presses==i);
  }
  api.memory.read=NULL;
  binds[FOCUSKEY][20]=false;
  api.memory.read=readPhone;
  api.natives.invoke=guardNative;
  focusPending=true;
  focusTick(300,false,chord);
  focusTick(330,false,chord);
  focusTick(370,false,chord);
  focusTick(390,false,chord);
  assert(hornGuards==3);
  binds[HORNKEY]['G']=true;
  api.input.is_key_down=pressingHorn;
  assert(!focusGuard() && hornGuards==3);
  api.input.is_key_down=NULL;
  binds[HORNKEY]['G']=false;
  assert(!guardCalls && !focusMask);
  binds[FOCUSKEY][126]=true;
  int startPresses=presses;
  for (int i=0;i<2;i++) {
    long now=500+i*200;
    assert(mouseShortcut(126,true));
    focusTick(now,false,chord);
    for(int j=1;j<=12;j++) {
      assert(vehicleFocusHeld(4));
      focusTick(now+j*10,false,chord);
    }
    assert(mouseShortcut(126,false) && !vehicleFocusHeld(4));
    focusTick(now+140,false,chord);
    assert(!focusPending && !focusMask && presses==startPresses+i+1);
    assert(!mouseCaptured[126] && !shortcutHeld[126]);
  }
  binds[FOCUSKEY][126]=false;
  mapContext=0x13ca01f9;
  scopeHeld=20;
  assert(!focusGuard() && !guardCalls);
  scopeHeld=0;
  for(unsigned k=124;k<=130;k++){
    binds[FOCUSKEY][k]=true;
    assert(mouseShortcut(k,true) && focusPending);
    focusTick(1000+k*100,false,chord);
    assert(focusMask==3 && mouseShortcut(k,false));
    focusTick(1030+k*100,false,chord);
    focusTick(1070+k*100,false,chord);
    focusTick(1080+k*100,false,chord);
    assert(guardCalls==6*(k-123));
    assert(!focusMask && !focusPending);
    binds[FOCUSKEY][k]=false;
  }
  api.natives.invoke=NULL;
  mapContext=0x1e420821;
  api.memory.read=NULL;
  api.title_base = 1;
  api.title_image_size = 0xab7b118;
  api.memory.read = readDoor;
  binds[PAUSEKEY][27] = binds[PAUSEKEY]['P'] = binds[FRONTSELECT][13] = true;
  for (int i = 0; i < 2; i++) {
    mapContext = i ? 0x201d8 : 0x3ca01f9;
    for (int j = 0; j < 3; j++) {
      unsigned k = (unsigned[]){27, 'P', 13}[j];
      assert(!key(0,k,true,0,0));
      assert(!key(0,k,false,0,0));
      assert(!requested);
    }
  }
  mapContext = 0;
  prompts[0][0] = 109;
  prompts[0][2] = 0x76a273f9;
  prompts[0][14] = 2;
  prompts[0][19] = 1;
  api.natives.invoke=actionNative;
  mapContext=0x1e420821;
  binds[SIGNALLEFT][37]=true;
  assert(gameplayKey(37,true,0) && gameplayKey(37,false,0));
  contextualTick();
  assert(sentCount==1 && sentIds[0]==action_id("INPUT_VEH_INDICATOR_LEFT"));
  binds[SIGNALLEFT][37]=false;
  mapContext=0x201d8;
  primary[MENUBACKKEY]=27; primary[FRONTSELECT]=13;
  binds[SCROLLDOWNKEY][130]=true; binds[SCROLLUPKEY][129]=true;
  prompts[0][0]=103; prompts[0][2]=0x156f7119;
  assert(detailsScroll(mapContext,130,100,throwEvent) && lookY==1);
  detailsRelease(210,throwEvent);
  assert(!lookY);
  assert(detailsScroll(mapContext,129,250,throwEvent) && lookY==-1);
  detailsRelease(0,throwEvent);
  assert(!lookY);
  prompts[1][0]=101; prompts[1][2]=0xc7b5340a;
  prompts[1][14]=2; prompts[1][19]=1;
  assert(!detailsScroll(mapContext,130,300,throwEvent));
  api.memory.read=interiorRead;
  assert(exitInterior(1,-1) && !exitInterior(1,1));
  interiorLock=1;
  assert(!exitInterior(1,-1));
  api.memory.read=readDoor;
  assert(!exitInterior(1,-1));
  prompts[0][2]=0x308588e6; prompts[1][2]=0x43dbf61f;
  touch=phone=phoneContext=touchEnabled=true;
  mapContext=0;
  binds[PHONELEFT][37]=binds[PHONERIGHT][39]=binds[PHONEACCEPT][13]=true;
  for(int i=0;i<3;i++) {
    unsigned k=(unsigned[]){37,39,13}[i];
    assert(phoneKey(k,true) && click==k);
    click=0;
    if(k==13) {
      assert(!adjustOwner);
    } else {
      long due=adjustDue;
      adjustRepeat(due-1); assert(!click);
      adjustRepeat(due); assert(click==k);
      click=0; adjustRepeat(due+104); assert(!click);
      adjustRepeat(due+105); assert(click==k); click=0;
    }
    assert(phoneKey(k,false) && !click && !adjustOwner);
  }
  prompts[0][2]=0x156f7119;
  assert(phoneKey(39,true) && !click && phoneKey(39,false));
  binds[PHONELEFT][37]=binds[PHONERIGHT][39]=binds[PHONEACCEPT][13]=false;
  touch=phone=phoneContext=false;
  puts("Interior lock and phone form direction/accept checks passed");
  memset(prompts[1],0,sizeof prompts[1]);
  mapContext=0x1e420821;
  prompts[0][0]=110;
  prompts[0][2]=RIDE_PROMPT;
  binds[PANELHOLD][128]=binds[PANELNEXT][124]=true;
  primary[PANELNEXT]=124;
  primary[COVERPAD]='Q';
  assert(!panelEdge(124,true));
  previous=16;
  assert(panelEdge(124,true));
  panelTick(100,true,cameraEvent);
  assert(cameraButton==0x300b);
  assert(panelEdge(124,true));
  panelTick(160,true,cameraEvent);
  assert(!cameraButton);
  previous=0;
  assert(panelEdge(124,false));
  panelTick(170,true,cameraEvent);
  assert(!panelCap && !panelEdge(124,true));
  binds[PANELHOLD][128]=binds[PANELNEXT][124]=false;
  assert(!rideEdge(125,true)); // regular driving
  mapContext=0x13ca01f9;
  assert(!rideEdge(125,true)); // same icon while walking
  mapContext=0x12420821;
  assert(!rideEdge(124,true));
  assert(rideEdge(125,true));
  rideTick(true,aimEvent);
  rideTick(true,aimEvent);
  assert(aimEdges==1 && !npcHeld && !npcStart);
  binds[BACK]['S']=true;
  assert(key(0,'S',true,0,0) && key(0,'S',false,0,0));
  binds[BACK]['S']=false;
  prompts[0][2]=1;
  assert(rideEdge(125,false));
  rideTick(true,aimEvent);
  assert(aimEdges==2 && !ridePad);
  prompts[0][2]=RIDE_PROMPT;
  assert(rideEdge(125,true));
  rideTick(true,aimEvent);
  mapContext=0x1e420821;
  rideTick(true,aimEvent);
  assert(aimEdges==4 && !rideKey && !ridePad);
  aimEdges=0;
  puts("RydeMe passenger RMB, release, back key and normal driving isolation passed");
  prompts[0][0]=116;
  prompts[0][2]=0x76a273f9;
  assert(gameplayKey(38,true,0));
  contextualTick();
  assert(sentCount==1);
  assert(gameplayKey(38,false,0));
  contextualTick();
  assert(sentCount==1);
  api.natives.invoke=vehicleNative;
  promptPads(100,true,cameraEvent);
  assert(!cameraButton && !npcHeld);
  previous=2;
  prompts[0][2]=0;
  assert(npcPrompt());
  prompts[0][14]=0;
  assert(!npcPrompt());
  prompts[0][14]=2;
  npcPending=npcPrompt();
  prompts[0][2]=0x76a273f9;
  promptPads(110,true,cameraEvent);
  assert(cameraButton==0x3000 && npcHeld);
  api.natives.invoke=actionNative;
  contextualTick();
  promptPads(130,true,cameraEvent);
  contextualTick();
  assert(sentCount==1 && cameraButton==0x3000);
  previous=0;
  promptPads(140,true,cameraEvent);
  contextualTick();
  assert(sentCount==1 && !localsCap);
  api.natives.invoke=vehicleNative;
  assert(!cameraButton && !npcHeld);
  // No Up picture is drawn before the local is targeted.
  prompts[0][0]=109;
  previous=2;
  assert(vehicleRmb(2,2,150));
  promptPads(200,true,cameraEvent);
  assert(!cameraButton);
  previous=0;
  assert(!vehicleRmb(0,0,210));
  promptPads(310,true,cameraEvent);
  assert(!cameraButton);
  previous=2;
  assert(vehicleRmb(2,2,320));
  promptPads(480,true,cameraEvent);
  assert(cameraButton==0x3000 && npcHeld);
  binds[PROVOKE]['F']=binds[LOCKON_NEG]['F']=true;
  previous=2;
  api.natives.invoke=actionNative;
  assert(gameplayKey('F',true,0));
  assert(gameplayKey('F',true,1));
  promptPads(490,true,cameraEvent);
  assert(sentCount==2 && sentIds[1]==action_id("INPUT_INTERACT_LOCKON_NEG"));
  binds[GREETKEY]['R']=true;
  assert(gameplayKey('R',true,0) && gameplayKey('R',true,1));
  promptPads(495,true,cameraEvent);
  promptPads(496,true,cameraEvent);
  assert(sentCount==3 && sentIds[2]==action_id("INPUT_INTERACT_LOCKON_POS"));
  assert(gameplayKey('R',false,0));
  binds[GREETKEY]['R']=false;
  api.natives.invoke=vehicleNative;
  previous=0;
  assert(!vehicleRmb(0,0,500));
  promptPads(500,true,cameraEvent);
  assert(gameplayKey('F',true,1) && gameplayKey('F',false,0));
  assert(!gameplayKey('F',true,0) && !gameplayKey('F',false,0));
  binds[PROVOKE]['F']=binds[LOCKON_NEG]['F']=false;
  assert(!cameraButton && !npcHeld);
  armed=true;
  promptPads(600,true,cameraEvent);
  assert(!vehicleRmb(2,2,620));
  armed=false;
  api.natives.invoke=actionNative;
  mapContext=0x38a01f9 | (1u<<INSPECT_ZOOM);
  binds[INSPECTKEY]['V']=true;
  assert(gameplayKey('V',true,0) && gameplayKey('V',false,0));
  promptPads(200,true,cameraEvent);
  assert(cameraButton==0x300d);
  promptPads(276,true,cameraEvent);
  assert(!cameraButton);
  // Holding zoom during exit must not transfer that press to weapon fire.
  previous=1;
  assert(gameplayKey('V',true,0) && gameplayKey('V',false,0));
  promptPads(300,true,cameraEvent);
  assert(!cameraButton && inspectPending);
  assert(drainZoom(1));
  promptPads(316,true,cameraEvent);
  assert(cameraButton==0x300d);
  mapContext=0x13ca01f9;
  promptPads(336,true,cameraEvent);
  assert(!cameraButton && drainZoom(1));
  assert(!drainZoom(0) && !drainZoom(1));
  previous=0;
  binds[INSPECTKEY]['V']=false;
  mapContext=0x13ca01f9;
  prompts[0][0]=129;
  primary[GALLERYKEY]='H'; binds[GALLERYKEY]['H']=true;
  assert(gameplayKey('H',true,0));
  contextualTick();
  assert(sentCount==4 && sentIds[3]==action_id("INPUT_GAME_MENU_EXTRA_OPTION"));
  prompts[0][14]=0;
  contextualTick();
  assert(gameplayKey('H',false,0) && !gameplayKey('H',true,0));
  prompts[0][0]=4; prompts[0][2]=0x76a273f9; prompts[0][14]=2;
  mapContext=0x1e420821;
  galleryPadTick(true,cameraEvent);
  assert(vehicleGalleryCap==129 && !cameraButton);
  expectIcon("rico:input_icons::Main_Button_1004","input_icons.Main_Button_829");
  expectIcon("rico:input_icons::Main_Button_1100","rico:input_icons::Main_Button_1100");
  primary[GALLERYKEY]='J';
  galleryPadTick(true,cameraEvent);
  expectIcon("rico:hud.input_icons::Main_Button_1004","hud.input_icons.Main_Button_831");
  primary[GALLERYKEY]='H';
  mapContext=0x13ca01f9;
  galleryPadTick(true,cameraEvent);
  assert(!vehicleGalleryCap);
  assert(gameplayKey('H',true,0) && galleryPadPending);
  assert(gameplayKey('H',false,0));
  galleryPadTick(true,cameraEvent);
  assert(cameraButton==0x3000);
  galleryPadTick(false,cameraEvent);
  assert(!cameraButton);
  prompts[0][14]=0;
  assert(!gameplayKey('H',true,0));
  // H opens directly to Next Image / Back. No Select or Zoom prompt.
  assert(galleryDeadline);
  phone=phoneContext=true; mapContext=0;
  binds[GALLERYZOOM][124]=binds[PHONELEFT][37]=binds[PHONERIGHT][39]=true;
  prompts[0][0]=103; prompts[0][2]=0x308588e6; prompts[0][14]=2;
  photoTick(100,true,cameraEvent);
  assert(galleryDirect && !photoKey(124,true));
  for(unsigned k=37;k<=39;k+=2) {
    assert(key(0,k,true,0,0) && key(0,k,false,0,0));
    photoTick(k*10,true,cameraEvent);
    assert(cameraButton==(k==37?0x3003:0x3001));
    photoTick(k*10+60,true,cameraEvent);
    assert(!cameraButton);
  }
  prompts[0][0]=101; prompts[0][2]=0x43dbf61f;
  photoTick(500,true,cameraEvent);
  assert(!galleryDirect && !photoKey(37,true));
  prompts[0][0]=103; prompts[0][2]=0x308588e6;
  photoTick(510,true,cameraEvent);
  assert(!galleryDirect);
  galleryRequest(520);
  galleryViewTick(3521,true);
  assert(!galleryDirect);
  prompts[0][14]=0;
  // Replay the transition from phone Select to the captured photo screen.
  sentCount=0;
  mapContext=0;
  phone=phoneContext=true;
  prompts[0][0]=109;
  prompts[0][2]=0x53296b75;
  binds[GALLERYZOOM][124]=binds[PHONELEFT][37]=binds[PHONERIGHT][39]=true;
  assert(!photoKey(124,true));
  prompts[0][14]=2;
  assert(photoKey(124,true));
  photoTick(600,true,cameraEvent);
  photoTick(625,true,cameraEvent);
  assert(photoKey(124,false));
  photoTick(640,true,cameraEvent);
  assert(sentCount==2 && sentIds[0]==PHOTO_ZOOM_ID && sentIds[1]==PHOTO_ZOOM_ID);
  assert(key(0,37,true,0,0) && key(0,37,true,1,0) && key(0,37,false,0,0));
  photoTick(650,true,cameraEvent);
  assert(cameraButton==0x3003);
  photoTick(710,true,cameraEvent);
  assert(!cameraButton);
  assert(key(0,39,true,0,0));
  photoTick(720,true,cameraEvent);
  assert(cameraButton==0x3001);
  prompts[0][2]=0x76a273f9;
  photoTick(725,true,cameraEvent);
  assert(!cameraButton && key(0,39,false,0,0) && !photoKey(124,true));
  phone=phoneContext=false;
  binds[GALLERYZOOM][124]=binds[PHONELEFT][37]=binds[PHONERIGHT][39]=false;
  puts("Gallery zoom hold, left/right tap, repeat and exit passed");
  prompts[0][14]=2;
  prompts[0][0]=109;
  mapContext=0;
  api.natives.invoke=NULL;
  assert(promptMatch(109,false));
  assert(!interactionPair(109));
  assert(!mouse(0,1,0,0,0)); // generic LMB is not a door kick
  assert(!mouse(0,3,0,0,0));
  assert(!mouse(0,0,0,0,0));
  prompts[1][0] = 127;
  prompts[1][19] = 1;
  assert(interactionPair(109));
  binds[AIMKEY][125] = true;
  mapContext=0x13ca01f9;
  binds[THROWKEY][124]=binds[BREAKKEY][124]=true;
  assert(itemContext(1,100)==BREAKKEY);
  api.input.is_key_down=drawDown;
  api.natives.invoke=drawNative;
  binds[HOLSTERKEY]['U']=binds[QUICKITEMKEY]['U']=true;
  propDrawTick();
  assert(!quickBlocks);
  bottleHand=true;
  propDrawTick();
  assert(quickBlocks==1);
  binds[QUICKITEMKEY]['U']=false;
  binds[QUICKITEMKEY]['I']=true;
  propDrawTick();
  assert(quickBlocks==1);
  binds[HOLSTERKEY]['U']=binds[QUICKITEMKEY]['I']=false;
  api.input.is_key_down=NULL;
  api.natives.invoke=NULL;
  assert(itemContext(1,100)==THROWKEY);
  binds[FIREKEY][124]=true;
  primary[FIREKEY]=124;
  binds[THROWKEY][124]=false;
  binds[THROWKEY]['T']=true;
  assert(itemPress(124,1,100) && !throwActive);
  binds[THROWKEY]['T']=false;
  binds[THROWKEY][124]=true;
  throwActive=true;
  itemHeld=124;
  itemAction=THROWKEY;
  itemMouse=1;
  assert(mouse(0,1,12,-9,0));
  throwTick(true,2100,.016,throwEvent);
  assert(throwActive && !throwReleases && lookX>0 && lookY>0);
  throwTick(true,5000,.016,throwEvent);
  assert(throwActive && !throwReleases && !lookX && !lookY);
  api.natives.invoke=lookNative;
  assert(mouse(0,1,-3,2,0) && mouse(0,1,-3,2,0));
  throwTick(true,5008,.016,throwEvent);
  assert(fabsf(lookX+6.f/28.8f)<.00001f && fabsf(lookY-4.f/28.8f)<.00001f);
  assert(!aimStick && !throwReleases);
  api.natives.invoke=NULL;
  assert(mouse(0,0,0,0,0));
  throwTick(true,5016,.016,throwEvent);
  throwTick(true,5032,.016,throwEvent);
  assert(!throwActive && throwReleases==1);
  for (int armed=0; armed<2; ++armed) {
    mapContext=armed ? 0x13ca01f9 : 0x13c821f9;
    weaponEquipped=armed;
    assert(!itemPress(124,3,100));
    itemAction=THROWKEY; itemMouse=1; itemHeld=124; throwActive=true;
    aimDX=9; aimStick=true;
    throwTick(throwAllowed(),5050,.016,throwEvent);
    assert(!throwActive && !itemMouse && !itemHeld && !aimStick && !aimDX);
    assert(throwReleases==2+armed);
  }
  weaponEquipped=false;
  mapContext=0x13ca01f9;
  api.natives.invoke=actionNative;
  sentCount=0;
  previous=2;
  propAimTick(true,100,aimEvent);
  mapContext=0x1b8a01f9;
  prompts[0][14]=0;
  propAimTick(true,110,aimEvent);
  assert(itemContext(3,110)==THROWKEY);
  prompts[0][14]=2;
  mapContext=0x13ca01f9;
  assert(aimEdges==1 && sentCount==2 && sentIds[0]==action_id("INPUT_AIM"));
  previous=0;
  propAimTick(true,120,aimEvent);
  assert(aimEdges==2 && !propAimHeld);
  previous=2;
  propAimTick(true,130,aimEvent);
  bottleHand=false;
  propAimTick(true,140,aimEvent);
  assert(aimEdges==4 && !propAimHeld);
  propAimTick(true,150,aimEvent);
  assert(aimEdges==4 && sentCount==3);
  previous=0;
  bottleHand=false;
  assert(itemContext(3,100)==BREAKKEY);
  prompts[1][19]=0;
  assert(itemContext(3,100)==THROWKEY);
  prompts[1][19]=1;
  sentCount=0;
  api.natives.invoke=actionNative;
  assert(itemPress(124,1,100));
  itemTick(100);
  assert(sentCount==1 && sentIds[0]==action_id("INPUT_MELEE_ATTACK_HOLD_ON"));
  itemHeld=0;
  binds[BREAKKEY][124]=false;
  binds[BREAKKEY]['B']=true;
  assert(itemPress(124,1,110) && !breakPending);
  assert(gameplayKey('B',true,0) && gameplayKey('B',false,0));
  itemTick(120);
  assert(sentCount==2);
  bottleHand=true;
  assert(!gameplayKey('B',true,0) && !breakPending);
  bottleHand=false;
  prompts[1][19]=0;
  assert(!itemPress(124,1,150));
  binds[BREAKKEY]['G']=true;
  primary[BREAKKEY]='G';
  updateDoorCap(150);
  assert(doorCap==128);
  const char *clickIcon="rico:input_icons::Main_Button_1109";
  const char *aimIcon="rico:input_icons::Main_Button_1110";
  panelCap=109;
  expectIcon(clickIcon,clickIcon);
  panelCap=0;
  localsCap=110;
  expectIcon("rico:input_icons::Main_Button_1116","input_icons.Main_Button_810");
  localsCap=112;
  expectIcon("rico:input_icons::Main_Button_816","input_icons.Main_Button_812");
  localsCap=0; seatedPhoneIcon=true;
  expectIcon("rico:input_icons::Main_Button_1116","input_icons.Main_Button_820");
  seatedPhoneIcon=false;
  const char *wheelArt="rico:input_icons::Main_Button_1120";
  expectIcon(wheelArt,wheelArt);
  const char *padUp="rico:input_icons::Main_Button_1004";
  expectIcon(padUp,padUp);
  tvTrigger=true;
  expectIcon(padUp,"input_icons.Main_Button_816");
  expectIcon("rico:hud.input_icons::Main_Button_1004","hud.input_icons.Main_Button_816");
  expectIcon("rico:hud.input_icons::Main_Button_1120","hud.input_icons.Main_Button_816");
  expectIcon("rico:input_icons::Main_Button_1005","rico:input_icons::Main_Button_1005");
  expectIcon(wheelArt,"input_icons.Main_Button_816");
  expectIcon("rico:input_icons::Main_Button_820","input_icons.Main_Button_816");
  expectIcon("rico:input_icons::Main_Button_1117","rico:input_icons::Main_Button_1117");
  tvTrigger=false;
  expectIcon(wheelArt,wheelArt);
  localsCap=0;
  expectIcon(clickIcon,"input_icons.Main_Button_828");
  expectIcon("rico:input_icons::Main_Button_1037","input_icons.Main_Button_828");
  expectIcon("rico:input_icons::Main_Button_809","input_icons.Main_Button_828");
  expectIcon(aimIcon,aimIcon);
  weaponEquipped=true;
  updateDoorCap(150);
  expectIcon(clickIcon,clickIcon);
  assert(!itemPress(124,3,150) && !itemPress('G',1,150));
  weaponEquipped=false;
  mapContext=0x38a01f9;
  updateDoorCap(150);
  assert(!doorCap && !itemPress(124,1,150) && !itemPress('G',1,150));
  expectIcon(clickIcon,clickIcon);
  prompts[1][19]=1;
  assert(!itemContext(3,150));
  prompts[1][19]=0;
  mapContext=0x13ca01f9;
  primary[BREAKKEY]='B';
  updateDoorCap(150);
  assert(doorCap==123);
  expectIcon(clickIcon,"input_icons.Main_Button_823");
  assert(bindingCap(127)==112 && bindingCap(112)==158);
  primary[BREAKKEY]=0;
  updateDoorCap(150);
  assert(!doorCap);
  expectIcon(clickIcon,clickIcon);
  primary[BREAKKEY]='G';
  bottleHand=true;
  updateDoorCap(150);
  assert(!doorCap);
  expectIcon(clickIcon,clickIcon);
  primary[BREAKKEY]=0;
  assert(!gameplayKey('G',true,0) && !breakPending);
  bottleHand=false;
  assert(gameplayKey('G',true,0) && gameplayKey('G',false,0));
  itemTick(150);
  assert(sentCount==3 && sentIds[2]==action_id("INPUT_MELEE_ATTACK_HOLD_ON"));
  prompts[0][14]=0;
  assert(!gameplayKey('G',true,0));
  prompts[0][14]=2;
  binds[BREAKKEY]['G']=false;
  prompts[1][19]=1;
  binds[BREAKKEY]['B']=binds[THROWKEY][124]=false;
  api.natives.invoke=NULL;
  assert(!throwing(1, 100));
  assert(throwing(3, 100));
  prompts[0][0] = 143; // V, Drink
  binds[USEITEM]['V'] = true;
  assert(!gameplayKey('V', true, 0));
  assert(usedItemAt && throwing(1, usedItemAt + 5000));
  assert(!throwing(1, usedItemAt + 16000));
  mapContext = 0x3ca01f9;
  primary[USEITEM] = 'V';
  binds[TAKEBEER]['F'] = true;
  binds[INTERACTKEY]['F'] = true;
  primary[INTERACTKEY] = 'F';
  assert(!gameplayKey('F',true,0) && !beerHeld && !beerUntil);
  assert(!gameplayKey('F',false,0));
  prompts[1][19]=0;
  assert(gameplayKey('F',true,0) && beerHeld == 'F');
  assert(gameplayKey('F',false,0) && !beerHeld);
  prompts[1][19]=1;
  binds[TAKEBEER]['V'] = binds[POVKEY]['V'] = true;
  assert(gameplayKey('V',true,0) && beerHeld == 'V');
  assert(gameplayKey('V',false,0));
  prompts[0][14] = 0;
  assert(!gameplayKey('V',true,0));
  prompts[0][14] = 2;
  mapContext = 0xa0820;
  api.input_ext.inject_key = shopInject;
  primary[FORWARD]='W'; primary[BACK]='S';
  primary[LEFTKEY]='A'; binds[MENULEFTKEY][37]=true;
  uint32_t savedTV[3][22];
  memcpy(savedTV,prompts,sizeof prompts);
  mapContext=0x13ca01f9;
  for(int i=0;i<3;i++) {
    prompts[i][0]=(unsigned[]){143,127,103}[i];
    prompts[i][2]=0x76a273f9; prompts[i][4]=0;
    prompts[i][14]=2; prompts[i][19]=1;
  }
  assert(!seatedPhonePrompt());
  prompts[0][0]=116; prompts[2][0]=100;
  assert(seatedPhonePrompt() && !tvControls(mapContext));
  prompts[0][0]=143; prompts[2][0]=103;
  assert(tvWheel(previous,1) && tvWheel(previous,-1));
  __typeof__(api.natives.invoke) savedInvoke=api.natives.invoke;
  api.natives.invoke=actionNative;
  assert(tvPulse(10,true,true) && !tvPulse(309,false,true));
  assert(tvPulse(310,false,true) && !tvPulse(414,false,true));
  assert(tvPulse(415,false,true) && !tvPulse(520,false,false));
  for(int mode=0;mode<2;mode++) {
    mapContext=mode?0xa0020:0x13ca01f9;
    for(unsigned k=37;k<=40;k++) {
      bool isolate=k==40 && !mode;
      sentCount=0;
      assert(gameplayKey(k,true,0)==isolate);
      assert(gameplayKey(k,true,1)==isolate);
      assert(gameplayKey(k,false,0)==isolate);
      tvTick(true,aimEvent); tvTick(true,aimEvent);
      assert(sentCount==isolate && !tvDownHeld);
      if(isolate) assert(sentIds[0]==action_id("INPUT_GAME_MENU_DOWN"));
    }
  }
  mapContext=0x13ca01f9;
  api.natives.invoke=savedInvoke; sentCount=0;
  primary[INTERACTKEY]='E'; prompts[1][0]=126;
  assert(tvControls(mapContext));
  prompts[1][0]=110; aimEdges=0;
  assert(tvMouse(0,2)); tvTick(true,aimEvent);
  prompts[1][0]=126;
  assert(tvMouse(2,2)); tvTick(true,aimEvent);
  assert(aimEdges==1 && tvPad);
  prompts[2][14]=0;
  assert(tvControls(mapContext) && !gameplayKey(39,true,0));
  mapContext=0xa0020;
  tvTick(true,aimEvent);
  assert(tvPad && tvTrigger && aimEdges==1);
  mapContext=0x13ca01f9;
  assert(tvMouse(2,0)); tvTick(true,aimEvent);
  assert(aimEdges==2 && !tvPad && !tvMouse(0,2));
  prompts[1][0]=127; primary[INTERACTKEY]='F';
  prompts[2][14]=0;
  assert(!tvControls(mapContext) && !tvWheel(previous,1));
  assert(gameplayKey(38,true,0) && gameplayKey(38,false,0));
  memcpy(prompts,savedTV,sizeof prompts);
  mapContext = 0xa0020;
  assert(tvWheel(previous,1) && tvWheel(previous,-1) && !tvWheel(previous,0));
  assert(tvMenu(mapContext) && !shopMenu(mapContext));
  mapContext = 0xa0820;
  mapContext=0x13ca01f9;
  memset(prompts,0,sizeof prompts);
  primary[CARDOORKEY]='F'; binds[CARDOORKEY]['F']=true;
  primary[BAGDROPKEY]='R'; binds[BAGDROPKEY]['R']=true;
  prompts[0][0]=139; prompts[0][2]=0xa9f2f468;
  prompts[0][14]=2; prompts[0][19]=1;
  api.natives.invoke=actionNative; sentCount=0;
  assert(gameplayKey('F',true,0) && gameplayKey('F',false,0));
  bagDoorTick(true); bagDoorTick(true);
  assert(sentCount==1 && sentIds[0]==action_id("INPUT_ENTER"));
  assert(!gameplayKey('R',true,0));
  prompts[1][0]=127; prompts[1][2]=0x76a273f9;
  prompts[1][14]=2; prompts[1][19]=1;
  assert(!gameplayKey('F',true,0));
  prompts[0][14]=0; prompts[1][14]=0;
  assert(!gameplayKey('F',true,0));
  mapContext=0xa0820; api.natives.invoke=savedInvoke; sentCount=0;
  // Captured Remove from Trunk and Exit. Suppress the entire R press,
  // even if the menu closes before release. F stays on the host path.
  memset(prompts,0,sizeof prompts);
  prompts[0][0]=127; prompts[0][2]=0xfbd7b3e6;
  prompts[1][0]=103; prompts[1][2]=0x9304938d;
  for(int i=0;i<2;i++) {prompts[i][14]=2; prompts[i][19]=1;}
  binds[SQUAREHOME]['R']=true;
  primary[MENUOPTIONKEY]='F'; binds[MENUOPTIONKEY]['F']=true;
  assert(!key(0,'F',true,0,0) && !key(0,'F',false,0,0));
  assert(key(0,'R',true,0,0) && key(0,'R',true,1,0));
  mapContext=0x13ca01f9;
  assert(key(0,'R',false,0,0) && !suppressedKey['R']);
  assert(!key(0,'R',true,0,0) && !key(0,'R',false,0,0));
  mapContext=0xa0820;
  prompts[1][14]=0;
  assert(!key(0,'R',true,0,0) && !key(0,'R',false,0,0));
  prompts[1][14]=2;
  binds[MENUOPTIONKEY]['R']=true;
  assert(!key(0,'R',true,0,0) && !key(0,'R',false,0,0));
  binds[MENUOPTIONKEY]['R']=false;
  memcpy(prompts,savedTV,sizeof prompts);
  puts("Trunk Square fallback, F, release, reload and explicit R binding passed");
  assert(!tvMenu(mapContext) && !tvWheel(previous,1) && !tvWheel(previous,-1));
  assert(gameplayKey(37,true,0) && direction=='A' && !signalPending);
  assert(gameplayKey(37,false,0) && !direction);
  assert(gameplayKey(38,true,0) && direction=='W');
  assert(gameplayKey(38,false,0) && !direction);
  assert(gameplayKey(40,true,0) && direction=='S');
  mapContext = 0x2420821;
  assert(gameplayKey(40,false,0) && !direction);
  for (unsigned k=33;k<=34;k++) {
    assert(gameplayKey(k,true,0));
    assert(gameplayKey(k,false,0));
  }
  mapContext = 0x1e420821;
  api.natives.invoke=vehicleNative;
  rideType=1;
  bikePoll(1000);
  assert(pedalBike && !motorcycle);
  binds[WHEELIE][17]=binds[MOTOLEAN][16]=true;
  binds[BIKEFAST][16] = true;
  assert(gameplayKey(16,true,0) && direction==162 && gameplayKey(16,false,0) && !direction);
  assert(gameplayKey(17,true,0) && direction==160 && gameplayKey(17,false,0) && !direction);
  rideType=2;
  bikePoll(1200);
  assert(!pedalBike && motorcycle);
  binds[BIKEFAST][16]=false;
  assert(gameplayKey(160,true,0) && direction==162 && gameplayKey(160,false,0) && !direction);
  assert(gameplayKey(162,true,0) && direction==160);
  rideType=0;
  bikePoll(1400);
  assert(!direction && !motorcycle && !pedalBike);
  rideType=3;
  bikePoll(1600);
  assert(motorcycle && !pedalBike);
  rideType=0;
  bikePoll(1800);
  assert(!motorcycle);
  api.natives.invoke=NULL;
  assert(idsCtx[CARHORN] == action_id("INPUT_VEH_HORN"));
  assert(!cycling(mapContext) && !gameplayKey(16,true,0));
  mapContext=0;
  api.input_ext.inject_key = NULL;
  prompts[0][0] = 109;
  usedItemAt = 0;
  prompts[0][4] = UINT32_MAX;
  assert(!interactionPair(109));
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
      bool expected = vehicle ? i == 0 || i == 1 || i == 3 : i != 0 && i != 4;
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
  profileReady=true;
  assert(key(0,'U',true,0,0) && key(0,'U',false,0,0));
  assignedKey['U']=true;
  assert(!key(0,'U',true,0,0));
  assignedKey['U']=false;
  binds[VIEWKEY][112]=binds[OPENMAP][112]=assignedKey[112]=true;
  assert(key(0,112,true,0,0) && requested && requested==directMapRequest);
  assert(!useView(1u<<MAPINPUT,1) && !focusPending);
  assert(key(0,112,false,0,0));
  requested=directMapRequest=0;
  assert(key(0, 'J', true, 0, 0));
  assert(key(0, 'L', true, 0, 0));
  assert(key(0, 'J', true, 1, 0));
  mapContext = 0;
  assert(key(0, 'J', false, 0, 0));
  assert(key(0, 'L', false, 0, 0));
  assert(!key(0, 'J', true, 0, 0));
  mapContext = 1u << VEHACCEL;
  assignedKey['J'] = true;
  assert(!key(0, 'J', true, 0, 0));
  assignedKey['J'] = false;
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
