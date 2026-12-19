#pragma once
#include "lighting_preview_pure.h"
#include "continuous_ap_fsm_pure.h"  // input validation only

// Preview is a passive observer of already received Body A inputs. It neither
// owns a TX slot nor takes the TX barrier. No task, bus writer or NVS key.
namespace lighting_preview {
static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
static State current;
static bool listening = false;
static uint32_t rxEpoch = 0, liveEpoch = 1;  // target initializes the barrier at 1

// Recovery publishes an epoch only. Never take another lock under the barrier.
static void noteEpoch(uint32_t epoch) {
  __atomic_store_n(&liveEpoch, epoch, __ATOMIC_RELEASE);
}
static void syncEpochLocked() {
  const uint32_t observed = __atomic_load_n(&liveEpoch, __ATOMIC_ACQUIRE);
  if (observed != rxEpoch) {
    stop(current);
    rxEpoch = observed;
  }
}

static bool supported() {
  return !vehicleProfileSetupMode && !vehicleProfileNvsError &&
      activeVehicleProfile == VEHICLE_MODEL_Y_LEGACY &&
      activeCanAIsBody() && activeCanBIsChassis();
}

// Read existing gates without changing their state or nesting locks. The
// target's PARK_STANDBY comes from a live gear source, not a timeout default.
static bool available(uint32_t now) {
  if (!supported() || !mcpReady || !twaiReady || canTasksStopping ||
      canTxAdministrativeHold || canMaintenanceActive() || canUsbTxHeld() ||
      __atomic_load_n(&canTxFreshMaskFast, __ATOMIC_ACQUIRE) != CAN_TX_FRESH_BOTH ||
      canPhysicalFreshMaskNow(now) != SUMMON_BUS_BOTH ||
      summonPriorityStateSnapshot(now) != SUMMON_PRIORITY_PARK_STANDBY) return false;
  portENTER_CRITICAL(&blinkAMux);
  const bool clear = activeTurn == STALK_IDLE && oneShotTurn == STALK_IDLE &&
                     blinkerTxRequestState.pendingDir == 0;
  portEXIT_CRITICAL(&blinkAMux);
  return clear;
}

static void observeBody(const can_frame &sample, uint32_t epoch, uint32_t received) {
  if (!__atomic_load_n(&listening, __ATOMIC_ACQUIRE)) return;
  const bool isStalk = sample.can_id == LEFTSTALK_ID;
  if (!isStalk && sample.can_id != VCLEFT_SWITCH_ID) return;
  const uint32_t now = (uint32_t)millis();
  const uint8_t *data = sample.data;
  const bool blocked = !epoch || now - received > 200u || !available(now) ||
      (isStalk ? (sample.can_dlc != 4 || (data[2] & 15u) != 0 ||
                  data[0] != leftStalkChecksumPure(data, data[1] & 15u))
               : sample.can_dlc != 8);
  portENTER_CRITICAL(&mux);
  syncEpochLocked();
  if (blocked || epoch != rxEpoch) {
    stop(current);
    portEXIT_CRITICAL(&mux);
    return;
  }
  // Both the web reader and RX use serialized processing time; an older
  // prefetched timestamp must not move the preview clock backwards.
  const uint32_t at = (uint32_t)millis();
  if (isStalk) {
    if (activeTurnSignalVariant == TURN_SIGNAL_STALK)
      stalk(current, at, (data[1] >> 4) & 3u);
    else resetHigh(current);
  } else if ((data[0] & 3u) == 1u) {
    if (!continuousApScrollFieldsValidPure(data)) resetFog(current);
    else wheel(current, at, wheelHeld(data));
  }
  portEXIT_CRITICAL(&mux);
}

// CAN A service cadence: expire RAM phases even when no relevant Body frame
// arrives and no browser is polling. This never takes the TX barrier or sends.
static void service() {
  if (!__atomic_load_n(&listening, __ATOMIC_ACQUIRE)) return;
  const uint32_t now = (uint32_t)millis();
  const bool ready = available(now);
  portENTER_CRITICAL(&mux);
  syncEpochLocked();
  if (!ready) stop(current);
  else tick(current, now);
  portEXIT_CRITICAL(&mux);
}

static void respond(bool update) {
  bool enable = false;
  const bool high = update && server.hasArg("highBeamStrobe");
  if (update && (server.args() != 1 ||
      (!high && !server.hasArg("rearFogStrobe")) ||
      !httpBoolArg(high ? "highBeamStrobe" : "rearFogStrobe", enable))) {
    server.send(400, "application/json", "{\"error\":\"invalid-preview-setting\"}");
    return;
  }
  const uint32_t epoch = __atomic_load_n(&liveEpoch, __ATOMIC_ACQUIRE);
  const bool capable = supported();
  const bool stalkOk = capable && activeTurnSignalVariant == TURN_SIGNAL_STALK;
  const bool ready = capable && available((uint32_t)millis());
  portENTER_CRITICAL(&mux);
  syncEpochLocked();
  const bool blocked = !ready || epoch != rxEpoch;
  // Revocation is always allowed, even when the gate or input has disappeared.
  const bool reject = update && enable && (blocked || (high && !stalkOk));
  if (blocked) stop(current);
  if (!stalkOk) resetHigh(current);
  if (update && !reject) {
    configure(current, high ? enable : current.highEnabled, high ? current.fogEnabled : enable);
    __atomic_store_n(&listening, current.highEnabled || current.fogEnabled, __ATOMIC_RELEASE);
  }
  tick(current, (uint32_t)millis());
  const State s = current;
  portEXIT_CRITICAL(&mux);

  server.sendHeader("Cache-Control", "no-store");
  if (reject) {
    server.send(409, "application/json", "{\"error\":\"preview-blocked\"}");
    return;
  }
  String body;
  JsonWriterArduino jw(body);
  jw.boolean("ok", true);
  jw.boolean("previewOnly", true);
  jw.boolean("supported", capable);
  jw.boolean("stalkSupported", stalkOk);
  jw.boolean("blocked", blocked);
  jw.boolean("highBeamStrobe", s.highEnabled);
  jw.boolean("rearFogStrobe", s.fogEnabled);
  jw.boolean("highBeamStrobeRunning", s.highRunning);
  jw.boolean("rearFogStrobeRunning", s.fogRunning);
  jw.boolean("previewHighLit", s.highLit);
  jw.boolean("previewFogLit", s.fogLit);
  jw.u32("highBeamEvents", s.highEvents);
  jw.u32("rearFogEvents", s.fogEvents);
  jw.finish();
  server.send(200, "application/json", body);
}
static void stats() { respond(false); }
static void update() { respond(true); }
}  // namespace lighting_preview
