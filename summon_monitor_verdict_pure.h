#pragma once
#include <stdint.h>

// A read-only interpretation of an already captured session snapshot.
// Unknown is deliberately distinct from idle, including at the exact TTL edge.
namespace summon_monitor_verdict {
struct Input {
  uint32_t now, acaAt, sprAt, acaFreshMs, sprFreshMs;
  bool haveAca, haveSpr, transportReady, session, acaOn, sprLatched, sprOn;
};
struct Result {
  const char *state;
  uint32_t validForMs, ageMs;
  bool ageKnown;
};
static inline Result classify(const Input &in) {
  Result out = {"unknown", 0u, 0u, false};
  if (!in.haveAca || !in.haveSpr || !in.acaAt || !in.sprAt) return out;
  out.ageKnown = true;
  const uint32_t acaAge = in.now - in.acaAt;
  const uint32_t sprAge = in.now - in.sprAt;
  out.ageMs = acaAge > sprAge ? acaAge : sprAge;
  if (!in.transportReady || acaAge > in.acaFreshMs || sprAge > in.sprFreshMs) return out;
  const uint32_t acaLeft = in.acaFreshMs - acaAge;
  const uint32_t sprLeft = in.sprFreshMs - sprAge;
  out.validForMs = acaLeft < sprLeft ? acaLeft : sprLeft;
  if (!out.validForMs) return out;
  if (in.session && in.acaOn && in.sprLatched && in.sprOn) out.state = "active";
  else if (!in.session && !in.acaOn && !in.sprLatched && !in.sprOn) out.state = "idle";
  else out.validForMs = 0;
  return out;
}
}  // namespace summon_monitor_verdict
