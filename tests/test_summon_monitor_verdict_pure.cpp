#include "../summon_monitor_verdict_pure.h"
#include <cassert>
#include <cstring>
#include <cstdio>

using namespace summon_monitor_verdict;
int main() {
  Input x = {1000, 0, 0, 750, 2500, false, false, true, false, false, false, false};
  Result r = classify(x);
  assert(!std::strcmp(r.state, "unknown") && !r.ageKnown && !r.validForMs);
  x.acaAt = x.sprAt = 1000; x.haveAca = x.haveSpr = true;
  r = classify(x);
  assert(!std::strcmp(r.state, "idle") && r.ageKnown && r.ageMs == 0 && r.validForMs == 750);
  x.now = 1750; r = classify(x);
  assert(!std::strcmp(r.state, "unknown") && r.validForMs == 0 && r.ageMs == 750);
  x.now = 1000; x.session = x.acaOn = x.sprLatched = x.sprOn = true;
  r = classify(x); assert(!std::strcmp(r.state, "active") && r.validForMs == 750);
  x.transportReady = false; r = classify(x);
  assert(!std::strcmp(r.state, "unknown") && !r.validForMs && r.ageKnown);
  x.transportReady = true; x.sprOn = false; r = classify(x);
  assert(!std::strcmp(r.state, "unknown") && !r.validForMs);
  std::puts("PASS: pure monitor verdict boundaries and contradictions; no CAN driver linked");
}
