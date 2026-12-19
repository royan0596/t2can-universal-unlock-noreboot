// Real preview observer, routing policy, JSON and update handlers. No TX,
// storage, GPIO, FreeRTOS or driver symbols are linked in this executable.
#include <cassert>
#include <cstdio>
#include <string>
#include "../summon_state_pure.h"
#include "../auto_blinker_pure.h"
#include "../text_format_pure.h"
#ifdef NDEBUG
#error Enable assertions
#endif

using portMUX_TYPE = int;
static const int portMUX_INITIALIZER_UNLOCKED = 0;
static int blinkAMux;
static int *lockOwner;
static void portENTER_CRITICAL(int *p) { assert(!lockOwner); lockOwner = p; }
static void portEXIT_CRITICAL(int *p) { assert(lockOwner == p); lockOwner = nullptr; }
#ifdef _MSC_VER
#define __atomic_load_n(p, order) (*(p))
#define __atomic_store_n(p, v, order) (*(p) = (v))
#endif
static uint32_t fixtureClock = 100;
static uint32_t millis() { return fixtureClock; }
static bool vehicleProfileSetupMode, vehicleProfileNvsError, canTasksStopping;
static bool maintenance, usbHeld, canTxAdministrativeHold, mcpReady = true, twaiReady = true;
static bool canMaintenanceActive() { return maintenance; }
static bool canUsbTxHeld() { return usbHeld; }
static uint8_t activeVehicleProfile = VEHICLE_MODEL_Y_LEGACY;
static uint8_t topology = VEHICLE_TOPOLOGY_STANDARD_BODY_CHASSIS;
static uint8_t activeTurnSignalVariant = TURN_SIGNAL_STALK;
static bool activeCanAIsBody() { return vehicleProfileCanAIsBody(activeVehicleProfile, topology); }
static bool activeCanBIsChassis() { return vehicleProfileCanBIsChassis(activeVehicleProfile, topology); }
static const uint8_t STALK_IDLE = 0, CAN_TX_FRESH_BOTH = 3;
static uint8_t activeTurn, oneShotTurn, canTxFreshMaskFast = 3, liveMask = 3;
static uint8_t canPhysicalFreshMaskNow(uint32_t) { return liveMask; }
static struct { uint8_t pendingDir; } blinkerTxRequestState;
static bool haveGear = true, remoteStart, session;
static void (*duringSnapshot)() = nullptr;
static uint8_t gear = TESLA_GEAR_P;
static uint8_t summonPriorityStateSnapshot(uint32_t) {
  assert(!lockOwner);
  if (duringSnapshot) duringSnapshot();
  return summonTxPriorityStatePure(haveGear, gear, remoteStart, session);
}
// Deliberately synthetic identifiers. All input is kept in memory.
enum { LEFTSTALK_ID = 1, VCLEFT_SWITCH_ID = 2 };
struct can_frame { uint32_t can_id; uint8_t can_dlc, data[8]; };

struct String {
  std::string s;
  void operator+=(const char *x) { s += x; }
  void operator+=(char x) { s += x; }
  void operator+=(unsigned long n) { s += std::to_string(n); }
  void operator+=(long n) { s += std::to_string(n); }
  void operator+=(const String &x) { s += x.s; }
};
#include "../json_writer_arduino.h"
static struct {
  std::string key, value, body;
  int code, count;
  bool noStore;
  int args() { return count; }
  bool hasArg(const char *k) { return key == k; }
  void sendHeader(const std::string &k, const std::string &v) {
    assert(!lockOwner && k == "Cache-Control" && v == "no-store");
    noStore = true;
  }
  void send(int status, const char *, const char *s) { assert(!lockOwner); code=status; body=s; }
  void send(int status, const char *type, const String &s) { send(status,type,s.s.c_str()); }
} server;
static bool httpBoolArg(const char *k, bool &out) {
  return server.hasArg(k) && parseHttpBoolPure(server.value.data(),server.value.size(),out,
                                              HttpBoolPolicy::StrictAliases);
}
#include "../lighting_preview.h"
namespace lp = lighting_preview;
static const char *highKey = "highBeamStrobe", *fogKey = "rearFogStrobe";
static void request(const char *key = nullptr, const char *value = "", int code = 200, int n = 1) {
  server = {};
  if (key) {
    server.key=key; server.value=value; server.count=n;
    lp::update();
  } else lp::stats();
  assert(server.code == code && !lockOwner);
  if (code == 200) assert(server.noStore && server.body.find("\"previewOnly\":true")!=std::string::npos);
}
static void input(uint8_t dir, uint32_t epoch=1) {
  fixtureClock += 50;
  can_frame f = {LEFTSTALK_ID,4,{}};
  f.data[1] = uint8_t(dir << 4);
  f.data[0] = leftStalkChecksumPure(f.data,0);
  lp::observeBody(f,epoch,fixtureClock);
}
static void gesture(uint32_t epoch=1) {
  for (int i=0;i<3;++i) {input(0,epoch);input(1,epoch);}
}
int main() {
  request();
  std::printf("OFF %s\n",server.body.c_str());
  gesture();
  assert(!lp::current.highEnabled && !lp::current.fogEnabled && !lp::current.highEvents);
  request("unknown","1",400); request(highKey,"?",400);
  request(fogKey,"1",400,2); request(highKey,"0",400,0);
  activeVehicleProfile=VEHICLE_MODEL_Y_JUNIPER; request(highKey,"1",409);
  activeVehicleProfile=VEHICLE_MODEL_Y_LEGACY;
  topology=VEHICLE_TOPOLOGY_STANDARD_PARTY_CHASSIS; request(fogKey,"1",409);
  topology=VEHICLE_TOPOLOGY_STANDARD_BODY_CHASSIS;
  activeTurnSignalVariant=TURN_SIGNAL_STALKLESS; request(highKey,"1",409);
  activeTurnSignalVariant=TURN_SIGNAL_STALK;
  for (bool *gate : {&vehicleProfileSetupMode,&vehicleProfileNvsError,&maintenance,&usbHeld,
                     &canTasksStopping,&canTxAdministrativeHold,&remoteStart,&session}) {
    *gate=true;request(fogKey,"1",409);*gate=false;
  }
  for (bool *gate : {&mcpReady,&twaiReady,&haveGear}) {
    *gate=false;request(highKey,"1",409);*gate=true;
  }
  for (uint8_t *gate : {&liveMask,&canTxFreshMaskFast}) {
    *gate=1; request(highKey,"1",409); *gate=2; request(fogKey,"1",409); *gate=3;
  }
  gear=TESLA_GEAR_D;request(highKey,"1",409);gear=TESLA_GEAR_P;
  assert(!lp::current.highEnabled && !lp::current.fogEnabled);
  request(highKey,"1");
  std::printf("HIGH %s\n",server.body.c_str());
  request(fogKey,"1");
  std::printf("BOTH %s\n",server.body.c_str());
  assert(!lp::current.highRunning && !lp::current.fogRunning);
  gesture();
  assert(lp::current.highEvents==1 && lp::current.highRunning);
  for (uint8_t *busy : {&activeTurn,&oneShotTurn,&blinkerTxRequestState.pendingDir}) {
    *busy=1;gesture();assert(!lp::current.highRunning);*busy=0;
  }
  assert(lp::current.highEvents==1);
  can_frame bad={LEFTSTALK_ID,4,{}};
  bad.data[0]=uint8_t(1+leftStalkChecksumPure(bad.data,0));
  gesture();lp::observeBody(bad,1,fixtureClock);assert(!lp::current.highRunning);
  gesture();input(0,0);assert(!lp::current.highRunning);
  gesture();lp::noteEpoch(2);request();assert(!lp::current.highRunning);
  gesture(1);assert(!lp::current.highRunning);
  gesture(2);assert(lp::current.highRunning);
  can_frame w={VCLEFT_SWITCH_ID,8,{0x29,0x65,0x3f,0,0,0,0x10,0}};
  lp::observeBody(w,2,fixtureClock);assert(!lp::current.fogRunning);
  w.data[0]=0x2a;w.data[2]=0;lp::observeBody(w,2,fixtureClock);
  w.data[0]=0x29;w.data[2]=0x3f;lp::observeBody(w,2,fixtureClock);assert(!lp::current.fogRunning);
  w.data[2]=0;lp::observeBody(w,2,fixtureClock);w.data[2]=0x3f;lp::observeBody(w,2,fixtureClock);
  assert(lp::current.fogRunning && lp::current.fogEvents==1);
  request();std::printf("RUN %s\n",server.body.c_str());
  lp::observeBody(w,2,fixtureClock-201);assert(!lp::current.highRunning && !lp::current.fogRunning);
  w.data[2]=0;lp::observeBody(w,2,fixtureClock);
  w.can_dlc=7;lp::observeBody(w,2,fixtureClock);
  w.can_dlc=8;w.data[2]=0x3f;lp::observeBody(w,2,fixtureClock);
  w.data[1]=0;lp::observeBody(w,2,fixtureClock);
  w.data[1]=0x65;lp::observeBody(w,2,fixtureClock);
  w.data[2]=0;lp::observeBody(w,2,fixtureClock);
  fixtureClock+=501;w.data[2]=0x3f;lp::observeBody(w,2,fixtureClock);
  assert(!lp::current.fogRunning && lp::current.fogEvents==1);
  gesture(2);session=true;request();
  std::printf("BLOCKED %s\n",server.body.c_str());
  assert(!lp::current.highRunning && server.body.find("\"blocked\":true")!=std::string::npos);
  request(highKey,"0");request(fogKey,"0");
  session=false;gesture(2);request();
  duringSnapshot=[](){lp::noteEpoch(3);};
  request(highKey,"1",409);
  duringSnapshot=nullptr;
  assert(!lp::current.highRunning && !lp::current.fogRunning && !lp::listening);
  std::puts("PASS: lighting API + observer, boot OFF, strict inputs, independent revocation, fresh Park only, epoch, turn and Summon interlocks; no TX driver linked");
}
