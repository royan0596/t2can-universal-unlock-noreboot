#pragma once

// Passive session telemetry only. Do not refresh the vehicle state on a GET.
static void httpSummonMonitor() {
  portENTER_CRITICAL(&stateMux);
  const bool session = gateSummoning;
  const bool acaOn = lastAca;
  const bool sprLatched = sprSeen;
  const bool sprOn = lastSprRaw != 0;
  const bool haveAca = acaValid;
  const bool haveSpr = sprValid;
  const uint32_t acaAt = lastAcaMillis;
  const uint32_t sprAt = lastSprMillis;
  portEXIT_CRITICAL(&stateMux);

  // Sample the clock after the snapshot: a racing update cannot appear to
  // be in the future. The monitor's zero timestamps mean "not observed".
  const uint32_t now = (uint32_t)millis();
  const bool knownAge = haveAca && haveSpr && acaAt != 0 && sprAt != 0;
  const bool fresh = knownAge &&
      summonAgeFreshPure(now, acaAt, SUMMON_ACA_FRESH_MS) &&
      summonAgeFreshPure(now, sprAt, SUMMON_SPR_FRESH_MS);
  uint32_t validFor = 0;
  if (fresh && mcpReady && twaiReady && !canTasksStopping &&
      !canTxAdministrativeHold && !canUsbTxHeld() && !canMaintenanceActive()) {
    const uint32_t acaLeft = SUMMON_ACA_FRESH_MS - (now - acaAt);
    const uint32_t sprLeft = SUMMON_SPR_FRESH_MS - (now - sprAt);
    validFor = acaLeft < sprLeft ? acaLeft : sprLeft;
  }
  const char *state = "unknown";
  // Never turn silence, a transitional observation or a stale latch into
  // a claim that the session is idle. This is not a vehicle motion signal.
  if (validFor && session && acaOn && sprLatched && sprOn) state = "active";
  else if (validFor && !session && !acaOn && !sprLatched && !sprOn) state = "idle";
  else validFor = 0;

  String body;
  JsonWriterArduino jw(body);
  jw.boolean("ok", true);
  jw.boolean("readOnly", true);
  jw.string("state", state);
  jw.boolean("distanceKnown", false);
  jw.u32("validForMs", validFor);
  if (knownAge) {
    // Report the older observation, including when it is stale.
    const uint32_t acaAge = now - acaAt;
    const uint32_t sprAge = now - sprAt;
    jw.u32("ageMs", acaAge > sprAge ? acaAge : sprAge);
  } else {
    jw.raw("ageMs", "null");
  }
  jw.finish();
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", body);
}
