#include <assert.h>
#include <stdio.h>
#include "../lighting_preview_pure.h"

using namespace lighting_preview;

static void gesture(State &s, uint32_t start) {
  for (uint32_t i = 0; i < 3; ++i) {
    stalk(s, start + i * 100u, 0);
    stalk(s, start + i * 100u + 50u, 1);
  }
}

static void permissions() {
  State s;
  gesture(s, 0);
  wheel(s, 300, false);
  wheel(s, 320, true);
  assert(!s.highEnabled && !s.fogEnabled && !s.highEvents && !s.fogEvents);
  configure(s, true, true);
  stalk(s, 330, 1);
  wheel(s, 330, true);
  assert(!s.pulls && !s.fogRunning);
  gesture(s, 400);
  wheel(s, 660, false);
  wheel(s, 670, true);
  assert(s.highRunning && s.fogRunning && s.highLit && s.fogLit);
  configure(s, false, true);
  assert(!s.highRunning && !s.highLit && s.fogRunning);
  configure(s, true, false);
  configure(s, true, true);
  wheel(s, 680, true);
  assert(!s.highRunning && !s.fogRunning && !s.fogLit);
  gesture(s, 700);
  wheel(s, 960, false);
  wheel(s, 970, true);
  stop(s);
  assert(s.highEnabled && s.fogEnabled && s.highEvents == 2 && s.fogEvents == 2);
  assert(!s.highLit && !s.fogLit && !s.highRunning && !s.fogRunning);
  wheel(s, 980, true);
  stalk(s, 980, 1);
  assert(!s.fogRunning && !s.pulls);
}

static void edgesAndTimeouts() {
  State s;
  configure(s, true, false);
  stalk(s, 0, 0);
  stalk(s, 10, 1);
  stalk(s, 15, 1);
  stalk(s, 20, 0);
  stalk(s, 49, 1);
  assert(s.pulls == 1);
  stalk(s, 50, 0);
  stalk(s, 51, 1);
  assert(s.pulls == 2);
  for (uint32_t t = 100; t <= 3100; t += 100) stalk(s, t, 0);
  stalk(s, 3110, 1);
  assert(s.pulls == 1 && !s.highEvents);
  stalk(s, 3120, 0);
  stalk(s, 3321, 1);  // no tick during the input outage
  assert(!s.pulls);
  gesture(s, 3400);
  tick(s, 3850);
  assert(s.highRunning);
  tick(s, 3851);
  assert(!s.highRunning && !s.highLit);
  gesture(s, 3900);
  stalk(s, 4160, 2);
  assert(!s.highRunning && !s.highLit);
  gesture(s, 4200);
  stalk(s, 4460, 3);
  assert(!s.highRunning && s.highEvents == 3);
}

static void clockBoundaries() {
  State s;
  configure(s, true, true);
  gesture(s, UINT32_MAX - 249u);  // start exactly at rollover
  assert(s.highRunning && s.highLit && s.highEvents == 1);
  stalk(s, 69, 0);
  assert(s.highLit);
  stalk(s, 70, 1);
  assert(s.highRunning && !s.highLit);
  stalk(s, 240, 0);  // skip two transitions
  assert(!s.highLit);
  stalk(s, 400, 0);
  stalk(s, 599, 1);
  assert(s.highRunning);
  stalk(s, 600, 0);
  stalk(s, 601, 1);
  assert(!s.highRunning && !s.highLit);
  gesture(s, 700);
  for (uint32_t t = 1050; t < 5950; t += 100) stalk(s, t, 0);
  assert(s.highRunning);
  stalk(s, 5950, 0);
  assert(!s.highRunning && !s.highLit && s.highEvents == 2);
}

static void fogBurst() {
  uint8_t sample[8] = {1, 0x20, 0x3f};
  assert(!wheelHeld(nullptr) && wheelHeld(sample));
  sample[0] = 2;
  assert(!wheelHeld(sample));
  sample[0] = 1;
  sample[2] = 0x1f;
  assert(!wheelHeld(sample));
  sample[2] = 0x20;
  assert(wheelHeld(sample));
  sample[1] = 0;
  assert(!wheelHeld(sample));
  State s;
  configure(s, false, true);
  const uint32_t start = UINT32_MAX - 50u;
  wheel(s, start - 1u, false);
  wheel(s, start, true);
  assert(s.fogRunning && s.fogLit);
  tick(s, start + 99u);
  assert(s.fogLit);
  tick(s, start + 100u);
  assert(!s.fogLit);
  wheel(s, start + 200u, false);
  wheel(s, start + 210u, true);
  assert(s.fogLit && s.fogEvents == 1);
  for (uint32_t i = 600; i <= 3800; i += 400) wheel(s, start + i, true);
  tick(s, start + 3999u);
  assert(s.fogRunning && !s.fogLit);
  wheel(s, start + 4000u, true);
  assert(!s.fogRunning && !s.fogLit && s.fogEvents == 1);
  wheel(s, start + 4100u, false);
  wheel(s, start + 4110u, true);
  tick(s, start + 4611u);
  assert(!s.fogRunning && !s.fogLit && !s.wheelKnown && s.fogEvents == 2);
  wheel(s, start + 5000u, true);
  assert(!s.fogRunning && s.fogEvents == 2);
}

int main() {
  permissions();
  edgesAndTimeouts();
  clockBoundaries();
  fogBurst();
  puts("PASS lighting preview: RAM permissions, gestures, conflict, bounds, rollover");
}
