#include "lighting_preview_host.h"

int main() {
  request();
  std::printf("OFF %s\n",server.body.c_str());
  gesture();
  assert(!lp::current.highEnabled && !lp::current.fogEnabled && !lp::current.highEvents);
  request("unknown","1",400); request(highKey,"?",400);
  request(fogKey,"1",400,2); request(highKey,"0",400,0);
  activeVehicleProfile=VEHICLE_MODEL_Y_JUNIPER; request(highKey,"1",409);
  activeVehicleProfile=VEHICLE_MODEL_Y_LEGACY;
  topology=VEHICLE_TOPOLOGY_STANDARD_PARTY_CHASSIS; request(fogKey,"1",409);
  topology=VEHICLE_TOPOLOGY_STANDARD_BODY_CHASSIS;
  activeTurnSignalVariant=TURN_SIGNAL_STALKLESS; request(highKey,"1",409);
  activeTurnSignalVariant=TURN_SIGNAL_STALK;
  for (bool *gate : {&vehicleProfileSetupMode,&vehicleProfileNvsError,&maintenance,&usbHeld,
                     &canTasksStopping,&canTxAdministrativeHold,&remoteStart,&session}) {
    *gate=true;request(fogKey,"1",409);*gate=false;
  }
  for (bool *gate : {&mcpReady,&twaiReady,&haveGear}) {
    *gate=false;request(highKey,"1",409);*gate=true;
  }
  for (uint8_t *gate : {&liveMask,&canTxFreshMaskFast}) {
    *gate=1; request(highKey,"1",409); *gate=2; request(fogKey,"1",409); *gate=3;
  }
  gear=TESLA_GEAR_D;request(highKey,"1",409);gear=TESLA_GEAR_P;
  assert(!lp::current.highEnabled && !lp::current.fogEnabled);
  request(highKey,"1");
  std::printf("HIGH %s\n",server.body.c_str());
  request(fogKey,"1");
  std::printf("BOTH %s\n",server.body.c_str());
  assert(!lp::current.highRunning && !lp::current.fogRunning);
  gesture();
  assert(lp::current.highEvents==1 && lp::current.highRunning);
  for (uint8_t *busy : {&activeTurn,&oneShotTurn,&blinkerTxRequestState.pendingDir}) {
    *busy=1;gesture();assert(!lp::current.highRunning);*busy=0;
  }
  assert(lp::current.highEvents==1);
  can_frame bad={LEFTSTALK_ID,4,{}};
  bad.data[0]=uint8_t(1+leftStalkChecksumPure(bad.data,0));
  gesture();lp::observeBody(bad,1,fixtureClock);assert(!lp::current.highRunning);
  gesture();input(0,0);assert(!lp::current.highRunning);
  gesture();lp::noteEpoch(2);request();assert(!lp::current.highRunning);
  gesture(1);assert(!lp::current.highRunning);
  gesture(2);assert(lp::current.highRunning);
  can_frame w={VCLEFT_SWITCH_ID,8,{0x29,0x65,0x3f,0,0,0,0x10,0}};
  lp::observeBody(w,2,fixtureClock);assert(!lp::current.fogRunning);
  w.data[0]=0x2a;w.data[2]=0;lp::observeBody(w,2,fixtureClock);
  w.data[0]=0x29;w.data[2]=0x3f;lp::observeBody(w,2,fixtureClock);assert(!lp::current.fogRunning);
  w.data[2]=0;lp::observeBody(w,2,fixtureClock);w.data[2]=0x3f;lp::observeBody(w,2,fixtureClock);
  assert(lp::current.fogRunning && lp::current.fogEvents==1);
  request();std::printf("RUN %s\n",server.body.c_str());
  // Quiesce clears the RAM phases before the task parks, not after recovery.
  maintenance=true;lp::service();
  assert(!lp::current.highRunning && !lp::current.fogRunning);
  assert(lp::current.highEnabled && lp::current.fogEnabled);
  maintenance=false;request();
  gesture(2);w.data[2]=0;lp::observeBody(w,2,fixtureClock);
  w.data[2]=0x3f;lp::observeBody(w,2,fixtureClock);
  assert(lp::current.highRunning && lp::current.fogRunning);
  canTasksStopping=true;lp::service();
  assert(!lp::current.highRunning && !lp::current.fogRunning);
  canTasksStopping=false;
  // CAN task service must stop stale phases without a fresh RX or HTTP GET.
  fixtureClock += 501;
  lp::service();
  assert(!lp::current.highRunning && !lp::current.fogRunning);
  assert(lp::current.highEnabled && lp::current.fogEnabled);
  request();
  assert(server.body.find("\"highBeamStrobeRunning\":false")!=std::string::npos);
  lp::observeBody(w,2,fixtureClock-201);assert(!lp::current.highRunning && !lp::current.fogRunning);
  w.data[2]=0;lp::observeBody(w,2,fixtureClock);
  w.can_dlc=7;lp::observeBody(w,2,fixtureClock);
  w.can_dlc=8;w.data[2]=0x3f;lp::observeBody(w,2,fixtureClock);
  w.data[1]=0;lp::observeBody(w,2,fixtureClock);
  w.data[1]=0x65;lp::observeBody(w,2,fixtureClock);
  w.data[2]=0;lp::observeBody(w,2,fixtureClock);
  fixtureClock+=501;w.data[2]=0x3f;lp::observeBody(w,2,fixtureClock);
  assert(!lp::current.fogRunning && lp::current.fogEvents==2);
  gesture(2);session=true;request();
  std::printf("BLOCKED %s\n",server.body.c_str());
  assert(!lp::current.highRunning && server.body.find("\"blocked\":true")!=std::string::npos);
  request(highKey,"0");request(fogKey,"0");
  session=false;gesture(2);request();
  duringSnapshot=[](){lp::noteEpoch(3);};
  request(highKey,"1",409);
  duringSnapshot=nullptr;
  assert(!lp::current.highRunning && !lp::current.fogRunning && !lp::listening);
  std::puts("PASS: lighting API + observer, boot OFF, strict inputs, independent revocation, fresh Park only, epoch, turn and Summon interlocks; no TX driver linked");
}
