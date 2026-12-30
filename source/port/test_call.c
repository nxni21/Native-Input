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
static uint32_t prompts[2][22];
static bool readDoor(uintptr_t addr, uint8_t *out, size_t len) {
  uint64_t value;
  switch (addr) {
  case 1 + 0x7bc5dd8: value = 0x1000; break;
  case 0x1000: value = 0x2000; break;
  case 0x1008: value = 0x58; break;
  case 0x100c: value = 2; break;
  case 0x2000: case 0x2058:
    memcpy(out, prompts[addr == 0x2058], len);
    return true;
  default: return false;
  }
  memcpy(out, &value, len);
  return true;
}
static int direction;
static bool shopInject(uintptr_t u, uint8_t k, bool down) {
  assert(k == 'W' || k == 'S' || k==160 || k==162);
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
static bool vehicleNative(uint64_t id,const uint64_t *args,size_t n,uint64_t *out,size_t size) {
  switch(id) {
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
int main(void) {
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
  assert(promptMatch(109,false));
  assert(!interactionPair(109));
  assert(!mouse(0,1,0,0,0)); // generic LMB is not a door kick
  assert(!mouse(0,3,0,0,0));
  assert(!mouse(0,0,0,0,0));
  prompts[1][0] = 127;
  prompts[1][19] = 1;
  assert(interactionPair(109));
  binds[AIMKEY][125] = true;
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
  assert(gameplayKey('F',true,0) && beerHeld == 'F');
  assert(gameplayKey('F',false,0) && !beerHeld);
  binds[TAKEBEER]['V'] = binds[POVKEY]['V'] = true;
  assert(gameplayKey('V',true,0) && beerHeld == 'V');
  assert(gameplayKey('V',false,0));
  prompts[0][14] = 0;
  assert(!gameplayKey('V',true,0));
  prompts[0][14] = 2;
  mapContext = 0xa0820;
  api.input_ext.inject_key = shopInject;
  primary[FORWARD]='W'; primary[BACK]='S';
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
  assert(key(0, 'J', true, 0, 0));
  assert(key(0, 'L', true, 0, 0));
  assert(key(0, 'J', true, 1, 0));
  mapContext = 0;
  assert(key(0, 'J', false, 0, 0));
  assert(key(0, 'L', false, 0, 0));
  assert(!key(0, 'J', true, 0, 0));
  mapContext = 1u << VEHACCEL;
  assignedJ = true;
  assert(!key(0, 'J', true, 0, 0));
  assignedJ = false;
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
