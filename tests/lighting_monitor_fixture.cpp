// Compiled only by test_lighting_joint.py. Same handlers and JSON writer as
// the dashboard, fake clock/observations/HTTP server, no device or bus writer.
// Every output record retains the exact response body, including for writes.
#define PREVIEW_JOINT_POLICY
#include "lighting_preview_host.h"
#include "../summon_monitor_web.h"

static void emit(const char *name, const char *endpoint) {
  assert(server.noStore && !lockOwner && !server.body.empty());
  std::printf("%s\t%s\t%d\t%s\n", name, endpoint, server.code, server.body.c_str());
}

static void readBoth(const char *name) {
  request();
  emit(name, "lights");
  server = {};
  httpSummonMonitor();
  assert(server.code == 200);
  emit(name, "session");
}

static void observe(uint32_t acaAge=0, uint32_t sprAge=0, uint32_t now=10000) {
  fixtureClock = now;
  gear118State = 1;
  gear118Raw = TESLA_GEAR_P;
  gear118Ms = now;
  acaValid = sprValid = true;
  lastAcaMillis = now - acaAge;
  lastSprMillis = now - sprAge;
  lastAca = gateSummoning = sprSeen = usbHeld = false;
  lastSprRaw = 0;
}

static void matrix() {
  // Preserve the five original read-only rows, in order. No permissions set.
  observe();
  acaValid = sprValid = false;
  lastAcaMillis = lastSprMillis = 0;
  readBoth("no_session_data");
  observe();
  readBoth("both_fresh_idle");
  observe(SUMMON_ACA_FRESH_MS, SUMMON_ACA_FRESH_MS);
  readBoth("at_first_expiry");
  observe();
  gateSummoning = lastAca = sprSeen = true;
  lastSprRaw = 1;
  readBoth("session_active");
  usbHeld = true;
  readBoth("usb_hold");
  observe();
  usbHeld = true;
  readBoth("usb_idle"); // isolate USB protection from a concurrent active session

  // Isolate each source's boundary. At exactly the deadline the original
  // priority may still reserve traffic, but no positive UI TTL remains.
  for (int i=-1; i<=1; ++i) {
    const char *suffix = i < 0 ? "_before" : i == 0 ? "_at" : "_after";
    observe(SUMMON_ACA_FRESH_MS + i, 0);
    readBoth((std::string("aca") + suffix).c_str());
    lastAca = true;
    readBoth((std::string("aca_one") + suffix).c_str());
    observe(0, SUMMON_SPR_FRESH_MS + i);
    readBoth((std::string("spr") + suffix).c_str());
    lastSprRaw = 1;
    readBoth((std::string("spr_one") + suffix).c_str());
    observe();
    gear118Ms -= SUMMON_GEAR_FRESH_MS + i;
    readBoth((std::string("gear") + suffix).c_str());
  }
  observe(740, 2450);
  readBoth("short_limits");
  observe(120, 2490);
  readBoth("long_limits");
  observe(20, 45, 5);
  readBoth("wrap");
  observe();
  lastAcaMillis = 0;
  readBoth("zero_timestamp");
  observe();
  sprValid = false;
  readBoth("missing_spr");
  observe();
  sprSeen = true;
  readBoth("latch_disagrees");
  observe();
  maintenance = true;
  readBoth("maintenance");
  maintenance = false;
  assert(!lp::listening && !lp::current.highEvents && !lp::current.fogEvents);
}

static void writes() {
  // A dropped HTTP response and a lost write are different. Replay the POST
  // response and subsequent GET separately in the UI, never synthesize either.
  observe();
  request(highKey,"1"); emit("high_on","write");
  readBoth("high_saved");
  request(highKey,"0"); emit("high_off","write");
  readBoth("off_saved");
  request(fogKey,"1"); emit("fog_on","write");
  readBoth("fog_saved");
  request(highKey,"1"); emit("both_on","write");
  readBoth("both_saved");
  gesture();
  lp::wheel(lp::current,fixtureClock,false);
  lp::wheel(lp::current,fixtureClock,true);
  readBoth("preview_running");
  observe(0,0,fixtureClock);
  gateSummoning = lastAca = sprSeen = true;
  lastSprRaw = 1;
  readBoth("interrupted");
  request(fogKey,"0"); emit("fog_off_while_blocked","write");
  readBoth("fog_off_readback");
  request(highKey,"0"); emit("high_off_while_blocked","write");
  request(highKey,"1",409); emit("denied","write");
  lp::noteEpoch(2); // recovery cannot restore revoked permissions
  observe(0,0,fixtureClock);
  readBoth("recovered");
  assert(!lp::listening);
}

int main() {
  matrix();
  writes();
  return 0;
}
