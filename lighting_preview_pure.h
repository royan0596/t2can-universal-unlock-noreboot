#pragma once
#include <stdint.h>

// RAM-only preview, adapted from febelery/t2can-universal-unlock
// 22da7b14f3d7abdd857c444ef138516cc64cc87f (see LICENSE.txt):
// lighting/lighting_reference_pure.h:964-974,1167-1222,1237-1334;
// lighting/lighting_strobe.h:22-56. No bus, hardware, or persistence API.
// The caller validates profile, bus, freshness, integrity and arbitration.
// Serialize all calls, use one monotonic millisecond clock and stop on gate loss.
namespace lighting_preview {
static constexpr uint32_t wheelFreshMs = 500u;
struct State {
  bool highEnabled = false, fogEnabled = false;
  bool highRunning = false, fogRunning = false;
  bool highLit = false, fogLit = false;  // simulated phases, not observed lights
  uint32_t highEvents = 0, fogEvents = 0;  // accepted starts, not phase changes
  bool stalkKnown = false, pulled = false, wheelKnown = false, held = false;
  uint8_t pulls = 0;
  uint32_t lastStalk = 0, firstEdge = 0, lastEdge = 0;
  uint32_t highStart = 0, fogStart = 0, lastWheel = 0;
};

static inline void resetHigh(State &s) {
  s.highRunning = s.highLit = s.stalkKnown = s.pulled = false;
  s.pulls = 0;
  s.lastStalk = s.firstEdge = s.lastEdge = s.highStart = 0;
}

static inline void resetFog(State &s) {
  s.fogRunning = s.fogLit = s.wheelKnown = s.held = false;
  s.fogStart = s.lastWheel = 0;
}

static inline void stop(State &s) {
  resetHigh(s);
  resetFog(s);
}

static inline void configure(State &s, bool high, bool fog) {
  if (!high || !s.highEnabled) resetHigh(s);
  if (!fog || !s.fogEnabled) resetFog(s);
  s.highEnabled = high;
  s.fogEnabled = fog;
}

// Derive only the current phase. A skipped sample never queues past activity.
// Elapsed unsigned differences also work when a preview starts at clock zero.
static inline void tick(State &s, uint32_t now) {
  if (s.stalkKnown && now - s.lastStalk > 200u) resetHigh(s);
  // A disconnected wheel cannot supply the release for a later gesture.
  if (s.wheelKnown && now - s.lastWheel > wheelFreshMs) resetFog(s);
  if (s.highRunning) {
    const uint32_t elapsed = now - s.highStart;
    if (elapsed >= 5000u) resetHigh(s);  // additional hard preview limit
    else s.highLit = (elapsed / 70u) % 2u == 0u;
  }
  if (s.fogRunning) {
    const uint32_t elapsed = now - s.fogStart;
    if (elapsed >= 20u * 2u * 100u) {
      s.fogRunning = s.fogLit = false;  // retain held latch until release
    } else s.fogLit = (elapsed / 100u) % 2u == 0u;
  }
}

static inline void stalk(State &s, uint32_t now, uint8_t direction) {
  tick(s, now);  // expire before accepting a new sample, not after
  if (!s.highEnabled) return;
  if (direction >= 2u) {  // driver's command or invalid input takes precedence
    resetHigh(s);
    return;
  }
  const bool edge = s.stalkKnown && !s.pulled && direction == 1u;
  s.stalkKnown = true;
  s.lastStalk = now;
  s.pulled = direction == 1u;
  if (!edge) return;
  if (s.highRunning) {
    if (now - s.highStart >= 600u) resetHigh(s);
    return;
  }
  if (s.pulls && now - s.lastEdge < 40u) return;
  s.lastEdge = now;
  if (!s.pulls || now - s.firstEdge > 3000u) {
    s.firstEdge = now;
    s.pulls = 0;
  }
  if (++s.pulls == 3u) {
    s.pulls = 0;
    s.highStart = now;
    s.highRunning = s.highLit = true;
    if (s.highEvents != UINT32_MAX) ++s.highEvents;
  }
}

// Caller must skip unrelated pages entirely, not pass them as releases.
// Input: validated eight-byte wheel sample from the expected multiplex page.
static inline bool wheelHeld(const uint8_t *data) {
  return data && (data[0] & 3u) == 1u && ((data[1] >> 4) & 3u) == 2u &&
         (data[2] & 0x20u) != 0u;  // sign bit of the six-bit wheel value
}

static inline void wheel(State &s, uint32_t now, bool held) {
  tick(s, now);
  if (!s.fogEnabled) return;
  s.lastWheel = now;
  if (s.wheelKnown && !s.held && held && !s.fogRunning) {
    s.fogStart = now;
    s.fogRunning = s.fogLit = true;
    if (s.fogEvents != UINT32_MAX) ++s.fogEvents;
  }
  s.wheelKnown = true;
  s.held = held;
}
}  // namespace lighting_preview
