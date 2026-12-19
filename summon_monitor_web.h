#pragma once
#include "summon_monitor_verdict_pure.h"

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
  const summon_monitor_verdict::Input input = {
      now, acaAt, sprAt, SUMMON_ACA_FRESH_MS, SUMMON_SPR_FRESH_MS,
      haveAca, haveSpr,
      mcpReady && twaiReady && !canTasksStopping && !canTxAdministrativeHold &&
          !canUsbTxHeld() && !canMaintenanceActive(),
      session, acaOn, sprLatched, sprOn};
  const summon_monitor_verdict::Result verdict = summon_monitor_verdict::classify(input);

  String body;
  JsonWriterArduino jw(body);
  jw.boolean("ok", true);
  jw.boolean("readOnly", true);
  jw.string("state", verdict.state);
  jw.boolean("distanceKnown", false);
  jw.u32("validForMs", verdict.validForMs);
  if (verdict.ageKnown) {
    jw.u32("ageMs", verdict.ageMs);
  } else {
    jw.raw("ageMs", "null");
  }
  jw.finish();
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", body);
}
