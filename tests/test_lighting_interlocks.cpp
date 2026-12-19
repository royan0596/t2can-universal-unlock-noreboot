#include "lighting_preview_host.h"
#include <algorithm>

namespace {
enum Pair { none, high, fog, both };
constexpr const char *names[] = {"-", "H", "F", "HF"};

void start(Pair enabled) {
  assert(!lockOwner);
  fixtureClock = 100;
  activeTurn = oneShotTurn = blinkerTxRequestState.pendingDir = 0;
  session = false;
  lp::current = {};
  lp::listening = false;
  lp::rxEpoch = 0;
  lp::noteEpoch(1);
  if (enabled & high) request(highKey, "1");
  if (enabled & fog) request(fogKey, "1");
  if (enabled & high) gesture();  // fixture observer
  if (enabled & fog) {           // decoded, synthetic wheel samples
    lp::wheel(lp::current, fixtureClock, false);
    lp::wheel(lp::current, fixtureClock, true);
  }
}

// Check a closed set of fields, not a guessed name for a missing sensor.
// A new API field requires reviewing the UNOBSERVABLE classification.
void row(const char *scenario, Pair enabled, Pair running, Pair phase,
         Pair started = both, bool blocked = false) {
  request();
  const std::string &json = server.body;
  assert(json.front() == '{' && json.back() == '}');
  const std::string fields = "," + json.substr(1, json.size() - 2) + ",";
  unsigned expected = 0;
  auto require = [&](const char *key, const char *value) {
    const std::string item = std::string(",\"") + key + "\":" + value + ",";
    if (fields.find(item) == std::string::npos)
      std::fprintf(stderr, "%s: expected %s, received %s\n", scenario, item.c_str(), json.c_str());
    assert(fields.find(item) != std::string::npos);
    ++expected;
  };
  require("ok", "true");
  require("previewOnly", "true");
  require("supported", "true");
  require("stalkSupported", "true");
  require("blocked", blocked ? "true" : "false");
  require("highBeamStrobe", enabled & high ? "true" : "false");
  require("rearFogStrobe", enabled & fog ? "true" : "false");
  require("highBeamStrobeRunning", running & high ? "true" : "false");
  require("rearFogStrobeRunning", running & fog ? "true" : "false");
  require("previewHighLit", phase & high ? "true" : "false");
  require("previewFogLit", phase & fog ? "true" : "false");
  require("highBeamEvents", started & high ? "1" : "0");
  require("rearFogEvents", started & fog ? "1" : "0");
  assert(std::count(json.begin(), json.end(), ':') == expected);
  assert(lp::listening == (enabled != none));
  std::printf("SIM_OK | %-31s | enabled=%-2s running=%-2s phase=%-2s starts=%-2s blocked=%d\n",
              scenario, names[enabled], names[running], names[phase], names[started], int(blocked));
}

void priority() {
  start(both);
  input(2);
  assert(!lp::current.highRunning && lp::current.fogRunning);
  row("H2 manual high takeover", both, fog, fog);
  std::puts("UNOBSERVABLE | H2 physical takeover acknowledgement: no sensor/ack field");
  struct Turn { const char *name; uint8_t *busy; };
  const Turn turns[] = {{"H2 active turn", &activeTurn},
                        {"H2 one-shot turn", &oneShotTurn},
                        {"H2 pending turn", &blinkerTxRequestState.pendingDir}};
  for (const auto &turn : turns) {
    start(both);
    *turn.busy = 1;
    input(0);
    // Test RX cancellation BEFORE a stats call could also clear the state.
    assert(!lp::current.highRunning && !lp::current.fogRunning);
    assert(!lp::current.highLit && !lp::current.fogLit && *turn.busy == 1);
    row(turn.name, both, none, none, both, true);
    assert(*turn.busy == 1);
    *turn.busy = 0;
    row("H2 turn cleared, no replay", both, none, none);
  }
}

void noLampFeedback() {
  start(none);
  row("F1 boot preview off", none, none, none, none);
  std::puts("UNOBSERVABLE | F1 original rear fog ON/OFF: no observed lamp state");
  start(fog);
  row("F1 fog preview lit", fog, fog, fog, fog);
  fixtureClock += 100;
  lp::wheel(lp::current, fixtureClock, false);
  row("F1 wheel released, dark phase", fog, fog, none, fog);
  std::puts("UNOBSERVABLE | F1 manual rear fog change: wheel release is not a lamp switch");
}

void overlap() {
  start(both);
  row("F2 simultaneous previews", both, both, both);
  fixtureClock += 70;
  row("F2 independent phases", both, both, fog);
  fixtureClock += 30;
  row("F2 both dark but still running", both, both, none);
  for (bool highFirst : {true, false}) {
    start(both);
    const Pair remaining = highFirst ? fog : high;
    const char *first = highFirst ? highKey : fogKey;
    const char *second = highFirst ? fogKey : highKey;
    request(first, "0");
    row(highFirst ? "F2 revoke high" : "F2 revoke fog", remaining, remaining, remaining);
    request(second, "0");
    row("F2 both revoked", none, none, none);
    request(first, "1");
    request(second, "1");
    row("F2 re-enable, no replay", both, none, none);
  }
  start(both);
  session = true;
  row("F2 shared gate lost", both, none, none, both, true);
  session = false;
  row("F2 gate restored, no replay", both, none, none);
  std::puts("UNOBSERVABLE | F2 physical release or restoration: no lamp feedback");
}
}  // namespace

int main() {
  std::puts("RAM ONLY | H=high F=rear fog -=neither | starts=one per listed preview");
  priority();
  noLampFeedback();
  overlap();
}
