#pragma once
static void httpLightingStats(){
  portENTER_CRITICAL(&lightingSettingsMux);
  const bool permission=lightingPermission,running=lightingState.run.running;
  const uint8_t brakeMode=lightingBrakeMode;
  const bool highStrobe=lightingHighStrobePermission,rearFog=lightingRearFogPermission,highRunning=lightingState.strobe.high.armed,fogRunning=lightingState.strobe.fogEdges!=0u;
  const uint32_t ok=lightingTxOk,fail=lightingTxFail;
  portEXIT_CRITICAL(&lightingSettingsMux);
  const uint32_t now=(uint32_t)millis();
  bool transport=false;
  if(canTxBarrierMutex&&xSemaphoreTake(canTxBarrierMutex,0)==pdTRUE){
    transport=lightingBodyBus()!=0u&&lightingTaskReady&&!canTxAdministrativeHold&&!canUsbTxHeld()&&!canMaintenanceActive()&&!canTasksStopping&&mcpReady&&twaiReady&&
      canTxBarrierAllowsMaskedPure(canTxBarrierState,canTxBarrierState.epoch,CAN_TX_FRESH_BOTH);
    xSemaphoreGive(canTxBarrierMutex);
  }
  const bool ap=lightingApSnapshot(now);
  String json;JsonWriterArduino jw(json);jw.boolean("ok",true);jw.boolean("apForcedHighBeam",permission);
  jw.boolean("highBeamStrobe",highStrobe);jw.boolean("rearFogStrobe",rearFog);jw.boolean("highBeamStrobeRunning",highRunning);jw.boolean("rearFogStrobeRunning",fogRunning);jw.u32("dynamicBrakeMode",brakeMode);jw.boolean("running",running);jw.boolean("apActive",ap);jw.boolean("transportReady",transport);
  jw.boolean("supported",lightingBodyBus()!=0u&&lightingTaskReady);jw.string("bus",lightingBodyBus()==1u?"CAN A":lightingBodyBus()==2u?"CAN B":"Unavailable");jw.boolean("stalkSupported",lightingBodyBus()!=0u&&lightingTaskReady&&activeTurnSignalVariant==TURN_SIGNAL_STALK);jw.u32("txOk",ok);jw.u32("txFail",fail);
  jw.finish();server.send(200,"application/json",json);
}
static void httpLightingUpdate(){
  if(!lightingBodyBus()){server.send(409,"application/json","{\"error\":\"lighting-not-supported-for-profile-topology\"}");return;}
  if(!lightingTaskReady){server.send(503,"application/json","{\"error\":\"lighting-task-unavailable\"}");return;}
  portENTER_CRITICAL(&lightingSettingsMux);bool permission=lightingPermission,highStrobe=lightingHighStrobePermission,rearFog=lightingRearFogPermission;uint8_t mode=lightingBrakeMode;portEXIT_CRITICAL(&lightingSettingsMux);
  const bool hasAp=server.hasArg("apForcedHighBeam"),hasBrake=server.hasArg("dynamicBrakeMode"),hasHigh=server.hasArg("highBeamStrobe"),hasFog=server.hasArg("rearFogStrobe");
  if(server.args()!=1||(!hasAp&&!hasBrake&&!hasHigh&&!hasFog)){server.send(400,"application/json","{\"error\":\"single-setting-required\"}");return;}
  if(server.hasArg("apForcedHighBeam")&&!httpBoolArg("apForcedHighBeam",permission)){server.send(400,"application/json","{\"error\":\"invalid-permission\"}");return;}
  if((server.hasArg("highBeamStrobe")&&!httpBoolArg("highBeamStrobe",highStrobe))||(server.hasArg("rearFogStrobe")&&!httpBoolArg("rearFogStrobe",rearFog))){server.send(400,"application/json","{\"error\":\"invalid-strobe-permission\"}");return;}
  if(server.hasArg("dynamicBrakeMode")){
    const String value=server.arg("dynamicBrakeMode");
    if(value!="0"&&value!="1"&&value!="2"){server.send(400,"application/json","{\"error\":\"invalid-brake-mode\"}");return;}
    mode=(uint8_t)value.toInt();
  }
  if(((server.hasArg("apForcedHighBeam")&&permission)||(server.hasArg("highBeamStrobe")&&highStrobe))&&activeTurnSignalVariant!=TURN_SIGNAL_STALK){server.send(409,"application/json","{\"error\":\"stalk-required\"}");return;}
  if(!lightingSettingsSave(permission,mode,highStrobe,rearFog)){server.send(503,"application/json","{\"error\":\"save-failed-or-busy\"}");return;}
  httpLightingStats();
}


