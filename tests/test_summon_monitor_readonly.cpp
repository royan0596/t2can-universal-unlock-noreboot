#include <cassert>
#include <cstdio>
#include <string>
#include "../summon_state_pure.h"

// Reject unlocked reads and make any write to the observed signals a compile
// error. No vehicle-control, storage or state-refresh helpers are linked.
static bool stateMux;
static unsigned locks;
static void portENTER_CRITICAL(bool *p) {
  assert(p == &stateMux && !*p);
  *p = true;
  ++locks;
}
static void portEXIT_CRITICAL(bool *p) {
  assert(p == &stateMux && *p);
  *p = false;
}
template <typename T> struct Observed {
  const T &value;
  operator T() const { assert(stateMux); return value; }
};
static struct {
  bool session, aca, latched;
  uint8_t raw;
  bool validA, validS;
  uint32_t atA, atS;
} live;
static const Observed<bool> gateSummoning{live.session}, lastAca{live.aca},
    sprSeen{live.latched}, acaValid{live.validA}, sprValid{live.validS};
static const Observed<uint8_t> lastSprRaw{live.raw};
static const Observed<uint32_t> lastAcaMillis{live.atA}, lastSprMillis{live.atS};
// Deliberately small, distinct fixture windows; the handler must use both.
static constexpr uint32_t SUMMON_ACA_FRESH_MS = 10, SUMMON_SPR_FRESH_MS = 20;
static uint32_t clockMs;
static bool mcpReady = true, twaiReady = true, canTasksStopping = false;
static bool canTxAdministrativeHold = false, held = false, maintenance = false;
static bool canUsbTxHeld() { return held; }
static bool canMaintenanceActive() { return maintenance; }
static uint32_t millis() { assert(!stateMux && locks == 1); return clockMs; }

struct String {
  std::string data;
  String() { assert(!stateMux); }
  void operator+=(const char *s) { data += s; }
  void operator+=(char c) { data += c; }
  void operator+=(unsigned long n) { data += std::to_string(n); }
  void operator+=(long n) { data += std::to_string(n); }
  void operator+=(const String &s) { data += s.data; }
};
#include "../json_writer_arduino.h"

static struct {
  bool noStore;
  std::string body;
  void sendHeader(const std::string &name, const std::string &value) {
    assert(!stateMux && name == "Cache-Control" && value == "no-store");
    noStore = true;
  }
  void send(int code, const std::string &type, const String &s) {
    assert(!stateMux && noStore && body.empty());
    assert(code == 200 && type == "application/json");
    body = s.data;
  }
} server;
#include "../summon_monitor_web.h"

static int cases;
static void check(const char *state, const char *age, unsigned remaining = 0) {
  server = {};
  locks = 0;
  httpSummonMonitor();
  assert(!stateMux && locks == 1);
  const std::string expected = std::string("{\"ok\":true,\"readOnly\":true,\"state\":\"")
      + state + "\",\"distanceKnown\":false,\"validForMs\":" + std::to_string(remaining)
      + ",\"ageMs\":" + age + "}";
  assert(server.body == expected);
  ++cases;
}

int main() {
  clockMs = 100;
  check("unknown", "null");
  live = {true, true, true, 1, true, true, 90, 80};
  check("unknown", "20");  // No time remains to display a fresh observation.
  live.atA = 99;
  live.atS = 81;
  check("active", "19", 1);
  check("active", "19", 1);  // A second read does not consume the state.
  mcpReady = false; check("unknown", "19"); mcpReady = true;
  twaiReady = false; check("unknown", "19"); twaiReady = true;
  canTasksStopping = true; check("unknown", "19"); canTasksStopping = false;
  canTxAdministrativeHold = true; check("unknown", "19"); canTxAdministrativeHold = false;
  maintenance = true; check("unknown", "19"); maintenance = false;
  held = true; check("unknown", "19"); held = false;
  live.atS = 80;
  live.atA = 89;
  check("unknown", "20");
  live.atA = 100;
  live.atS = 79;
  check("unknown", "21");
  live.atS = 0;
  check("unknown", "null");
  live.atS = 99;
  live.validA = false;
  check("unknown", "null");
  live.validA = true;
  live.validS = false;
  check("unknown", "null");

  // Every inconsistent or transitional combination must be unknown.
  for (unsigned i = 0; i < 16; ++i) {
    live = {bool(i & 1), bool(i & 2), bool(i & 4), uint8_t(i & 8),
            true, true, 95, 99};
    check(i == 0 ? "idle" : i == 15 ? "active" : "unknown", "5", i == 0 || i == 15 ? 5 : 0);
  }
  clockMs = 3;
  live = {false, false, false, 0, true, true, UINT32_MAX - 4, 2};
  check("idle", "8", 2);
  live.atA = UINT32_MAX - 7;
  check("unknown", "11");
  live.atA = 0;
  check("unknown", "null");
  live.atA = live.atS = clockMs;
  check("idle", "0", 10);
  std::printf("PASS: %d read-only summon monitor cases\n", cases);
}
