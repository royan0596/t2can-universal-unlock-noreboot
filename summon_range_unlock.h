#pragma once
#include "summon_range_unlock_pure.h"

// Summon range unlock ("无限距离召唤") for Standard 3/Y Body+Chassis.
// Spec source: P4can-No-Reboot README (summon_range_unlock.h is not open in the
// local snapshot; this is a reimplementation from the published frame spec).
//
// Stock summon treats the phone GPS in 0x3DB UI_phoneLocationStatus as "where
// the operator is" and stops beyond ~30 m. This module overlays the car's own
// GPS (0x309 UI_locationStatus) onto the coordinate fields of 0x3DB and keeps a
// 10 Hz heartbeat, so the car always believes the phone is beside it.
//
// Safety boundary:
//   · Bypass overlay only: stock frames are never blocked; the factory deadman
//     (release-to-stop, 0x3F8 heartbeat path) is untouched.
//   · Only transmits while a genuine stock 0x3DB was seen within 5 s AND car
//     coordinates are fresh (5 s). No stock session => no synthesis.
//   · byte7 precision bits and the 0x3DC target point are never modified.
//   · Standard Body+Chassis only; YL (Party+VH) is unsupported per spec.
//   · Switch defaults OFF, NVS-persisted; CAN task never writes flash.
//   · Bus routing assumption: 0x309/0x3DB observed on CAN B (Chassis), like
//     other UI frames (0x3F8/0x238) in this topology. VERIFY WITH CAPTURE on
//     the 2022 Model Y RWD before trusting the distance diagnostics.
//
// The 30 m stop disappears because the coordinates are replaced; there is no
// separate "limit" register to clear. ~35 m BLE disconnects still happen;
// re-continue the session afterwards.

#define SRU_NS "summon"
#define SRU_KEY_ON "rangeOn"

static volatile bool sruEnabled = false;
static portMUX_TYPE sruMux = portMUX_INITIALIZER_UNLOCKED;

struct SruState {
  uint8_t loc[8] = {}, stock[8] = {}, modified[8] = {};
  bool locValid = false, modifiedValid = false;
  uint32_t locMs = 0, stockMs = 0, lastHbMs = 0;
  uint32_t rx309 = 0, rx3db = 0, echoOk = 0, echoFail = 0;
  uint32_t hbOk = 0, hbFail = 0, busy = 0, gated = 0;
  int32_t carLat = 0, carLon = 0, phoneLat = 0, phoneLon = 0;
  float stockM = -1.0f;
  int32_t lastErr = 0;
};
static SruState sruState;
static uint32_t sruEpoch=0,sruGeneration=1;
// Caller holds sruMux; preserve diagnostic counters, invalidate all evidence.
static void sruClearEvidenceLocked(uint32_t epoch){
  sruEpoch=epoch;sruState.locValid=sruState.modifiedValid=false;
  sruState.locMs=sruState.stockMs=sruState.lastHbMs=0;sruState.stockM=-1.0f;
  memset(sruState.loc,0,8);memset(sruState.stock,0,8);memset(sruState.modified,0,8);
  sruState.carLat=sruState.carLon=sruState.phoneLat=sruState.phoneLon=0;
}
static void sruInvalidateForEpoch(uint32_t epoch){
  portENTER_CRITICAL(&sruMux);sruClearEvidenceLocked(epoch);portEXIT_CRITICAL(&sruMux);
}
static uint32_t sruEpochSnapshot(){
  if(!canTxBarrierMutex||xSemaphoreTake(canTxBarrierMutex,0)!=pdTRUE)return 0;
  const uint32_t epoch=canTxBarrierState.epoch;xSemaphoreGive(canTxBarrierMutex);return epoch;
}

static bool sruSupported() {
  return vehicleProfileTopologyValid(activeVehicleProfile, activeVehicleTopology) &&
         activeCanBIsChassis() && !activeProfileIsYl();
}

static void sruLoad() {
  Preferences p;
  if (p.begin(SRU_NS, true)) {
    sruEnabled = p.getBool(SRU_KEY_ON, false);
    p.end();
  }
}

// Web task only.
static bool sruSave(bool on) {
  if(!canTxBarrierMutex)return false;
  Preferences p;
  if (!p.begin(SRU_NS, false)) return false;
  const bool ok = p.putBool(SRU_KEY_ON, on) == sizeof(bool) && p.getBool(SRU_KEY_ON, !on) == on;
  p.end();
  if(!ok)return false;
  // NVS is outside the shared TX barrier. The live transition and cancellation
  // are committed under the enqueue barrier before returning success.
  if(xSemaphoreTake(canTxBarrierMutex,portMAX_DELAY)!=pdTRUE)return false;
  portENTER_CRITICAL(&sruMux);
  if(sruEnabled!=on||!on)++sruGeneration;
  if(!on)sruClearEvidenceLocked(canTxBarrierState.epoch);
  sruEnabled=on;
  portEXIT_CRITICAL(&sruMux);xSemaphoreGive(canTxBarrierMutex);
  return true;
}

// Single barrier-lock transmit: epoch read, gate check and enqueue under one
// lock. Deliberately skips twaiNonSummonAdmissionOpen(): this feature operates
// during Summon; the Park/Summon TX block exemption is the admission boundary.
static esp_err_t sruTransmitLocked(const twai_message_t &msg,uint32_t expectedEpoch,uint32_t expectedGeneration) {
  if (!canTxBarrierMutex || xSemaphoreTake(canTxBarrierMutex, 0) != pdTRUE)
    return ESP_ERR_TIMEOUT;
  const uint32_t epoch = canTxBarrierState.epoch;
  portENTER_CRITICAL(&sruMux);
  const bool admitted=sruEnabled&&expectedGeneration==sruGeneration&&expectedEpoch!=0u&&expectedEpoch==epoch&&sruEpoch==epoch&&
    sruGatePure(true,sruSupported(),(uint32_t)millis(),sruState.stockMs,sruState.locMs);
  portEXIT_CRITICAL(&sruMux);
  esp_err_t err = ESP_ERR_INVALID_STATE;
  if (admitted && !canTxAdministrativeHold && !canUsbTxHeld() && !canMaintenanceActive() && !canTasksStopping && twaiReady && epoch != 0u &&
      canTxBarrierAllowsMaskedPure(canTxBarrierState, epoch, CAN_TX_FRESH_VH))
    err = twai_transmit(&msg, 0);
  xSemaphoreGive(canTxBarrierMutex);
  canBTraceRecordTx(&msg, err, CAN_TX_TRACE_SOURCE_DEFAULT);
  return err;
}

// CAN B dispatch: car's own GPS. Telemetry is recorded even when disabled so
// routing/layout can be verified before ever transmitting.
static void sruObserveLocation(const twai_message_t &f, uint32_t ms,uint32_t rxEpoch=0) {
  if (f.extd || f.rtr || f.data_length_code != 8u) return;
  const uint32_t epoch=rxEpoch?rxEpoch:sruEpochSnapshot();if(!epoch)return;
  portENTER_CRITICAL(&sruMux);
  if(sruEpoch!=epoch)sruClearEvidenceLocked(epoch);
  memcpy(sruState.loc, f.data, 8);
  sruState.locValid = true;
  sruState.locMs = ms ? ms : 1u;
  sruState.carLat = sruDecodeLatPure(f.data);
  sruState.carLon = sruDecodeLonPure(f.data);
  ++sruState.rx309;
  portEXIT_CRITICAL(&sruMux);
}

// CAN B dispatch: stock phone location. Record telemetry, then overlay the car
// coordinates and echo the modified frame back onto the same bus.
static void sruObservePhone(const twai_message_t &f, uint32_t ms,uint32_t rxEpoch=0) {
  if (f.extd || f.rtr || f.data_length_code != 8u) return;
  const uint32_t stamp = ms ? ms : 1u;
  const uint32_t epoch=rxEpoch?rxEpoch:sruEpochSnapshot();if(!epoch)return;
  uint32_t generation=0;
  twai_message_t out = {};
  bool send = false;
  portENTER_CRITICAL(&sruMux);
  if(sruEpoch!=epoch)sruClearEvidenceLocked(epoch);
  generation=sruGeneration;
  SruState &s = sruState;
  ++s.rx3db;
  s.stockMs = stamp;
  memcpy(s.stock, f.data, 8);
  s.phoneLat = sruDecodeLatPure(f.data);
  s.phoneLon = sruDecodeLonPure(f.data);
  if (s.locValid)
    s.stockM = sruDistanceMetersPure(s.carLat, s.carLon, s.phoneLat, s.phoneLon);
  if (sruEnabled) {
    if (sruGatePure(true, sruSupported(), stamp, s.stockMs, s.locMs)) {
      memcpy(s.modified, f.data, 8);
      sruCopyCoordsPure(s.loc, s.modified);
      s.modifiedValid = true;
      out.identifier = SRU_ID_PHONE;
      out.data_length_code = 8;
      memcpy(out.data, s.modified, 8);
      send = true;
    } else {
      ++s.gated;
    }
  }
  portEXIT_CRITICAL(&sruMux);
  if (!send) return;
  const esp_err_t err = sruTransmitLocked(out,epoch,generation);
  portENTER_CRITICAL(&sruMux);
  sruState.lastErr = (int32_t)err;
  if (err == ESP_ERR_TIMEOUT) ++sruState.busy;
  else if (err == ESP_OK) {
    ++sruState.echoOk;
    sruState.lastHbMs = stamp;  // echo counts as a beat; keep total cadence at 10 Hz
  } else ++sruState.echoFail;
  portEXIT_CRITICAL(&sruMux);
}

// CAN B service segment: 10 Hz heartbeat while the stock session is live.
// Rebuilt from the latest stock payload + latest car GPS on every beat.
static void sruTick() {
  portENTER_CRITICAL(&sruMux);const bool enabled=sruEnabled;portEXIT_CRITICAL(&sruMux);
  if(!enabled)return;
  const uint32_t epoch=sruEpochSnapshot();
  if(!epoch){portENTER_CRITICAL(&sruMux);++sruState.busy;portEXIT_CRITICAL(&sruMux);return;}
  uint32_t generation=0;
  const uint32_t now = (uint32_t)millis();
  twai_message_t out = {};
  bool send = false;
  portENTER_CRITICAL(&sruMux);
  if(sruEpoch!=epoch)sruClearEvidenceLocked(epoch);
  generation=sruGeneration;
  SruState &s = sruState;
  if (sruGatePure(sruEnabled, sruSupported(), now, s.stockMs, s.locMs) && s.modifiedValid &&
      (s.lastHbMs == 0u || (uint32_t)(now - s.lastHbMs) >= SRU_PERIOD_MS)) {
    memcpy(s.modified, s.stock, 8);
    sruCopyCoordsPure(s.loc, s.modified);
    out.identifier = SRU_ID_PHONE;
    out.data_length_code = 8;
    memcpy(out.data, s.modified, 8);
    send = true;
  }
  portEXIT_CRITICAL(&sruMux);
  if (!send) return;
  const esp_err_t err = sruTransmitLocked(out,epoch,generation);
  portENTER_CRITICAL(&sruMux);
  sruState.lastErr = (int32_t)err;
  if (err == ESP_ERR_TIMEOUT) {
    ++sruState.busy;  // lock busy: retry next loop, do not advance the cadence
  } else {
    sruState.lastHbMs = now ? now : 1u;
    if (err == ESP_OK) ++sruState.hbOk;
    else ++sruState.hbFail;
  }
  portEXIT_CRITICAL(&sruMux);
}

static void sruStatsAppend(JsonWriterArduino &jw) {
  portENTER_CRITICAL(&sruMux);
  const SruState s = sruState;
  const bool enabled=sruEnabled;
  portEXIT_CRITICAL(&sruMux);
  const uint32_t now = (uint32_t)millis();
  const bool supported = sruSupported();
  jw.boolean("enabled", enabled);
  jw.boolean("supported", supported);
  jw.boolean("stockFresh", s.stockMs != 0u && (uint32_t)(now - s.stockMs) <= SRU_STOCK_FRESH_MS);
  jw.boolean("locFresh", s.locMs != 0u && (uint32_t)(now - s.locMs) <= SRU_LOC_FRESH_MS);
  jw.boolean("active", sruGatePure(enabled, supported, now, s.stockMs, s.locMs));
  jw.u32("rx309", s.rx309);
  jw.u32("rx3db", s.rx3db);
  jw.u32("echoOk", s.echoOk);
  jw.u32("echoFail", s.echoFail);
  jw.u32("hbOk", s.hbOk);
  jw.u32("hbFail", s.hbFail);
  jw.u32("busy", s.busy);
  jw.u32("gated", s.gated);
  jw.i32("carLat", s.carLat);
  jw.i32("carLon", s.carLon);
  jw.i32("phoneLat", s.phoneLat);
  jw.i32("phoneLon", s.phoneLon);
  jw.fixed("stockM", (int32_t)(s.stockM * 10.0f), 1);
  jw.i32("lastErr", s.lastErr);
}
