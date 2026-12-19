#pragma once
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
#ifdef PREVIEW_JOINT_POLICY
#include "preview_policy_from_target.inc"
#else
static bool haveGear = true, remoteStart, session;
static void (*duringSnapshot)() = nullptr;
static uint8_t gear = TESLA_GEAR_P;
static uint8_t summonPriorityStateSnapshot(uint32_t) {
  assert(!lockOwner);
  if (duringSnapshot) duringSnapshot();
  return summonTxPriorityStatePure(haveGear, gear, remoteStart, session);
}
#endif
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
  void send(int status, const char *type, const char *s) {
    assert(!lockOwner && !code && body.empty());
    assert(type && std::string(type)=="application/json" && s && *s);
    code=status; body=s;
  }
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
