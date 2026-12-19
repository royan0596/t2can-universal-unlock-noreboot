#include <cassert>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <vector>
#include <string>
#include <map>
#include <atomic>
#include <mutex>
#include <condition_variable>
#include <thread>
#include <chrono>
using portMUX_TYPE=int;using esp_err_t=int;
constexpr int portMUX_INITIALIZER_UNLOCKED=0,pdTRUE=1,ESP_OK=0,ESP_FAIL=-1,ESP_ERR_INVALID_STATE=-2;
constexpr uint8_t P4_BODY=0,P4_CHASSIS=1,STALK_IDLE=0,TURN_SIGNAL_STALK=1;
#define pdMS_TO_TICKS(x) (x)
int canTxBarrierMutex=1,stateMux=0,nagCtxMux=0,blinkAMux=0;thread_local bool held=false;bool ready=true,passive=false,canTxAdministrativeHold=false,admission=true;
static std::atomic<uint32_t> barrierTakes{0};
uint32_t now=100;struct{uint32_t epoch=3;}canTxBarrierState;
bool barrierOpen=true,twaiReady=true;bool &mcpReady=ready;constexpr uint8_t CAN_TX_FRESH_BOTH=3;
bool canTxBarrierAllowsMaskedPure(decltype(canTxBarrierState)&,uint32_t,uint8_t){return barrierOpen;}
uint8_t activeVehicleProfile=3,activeVehicleTopology=2;constexpr uint8_t VEHICLE_MODEL_YL=1,VEHICLE_MODEL_Y_LEGACY=3;
bool activeProfileIsModelS2017(){return activeVehicleProfile==6;}
bool activeCanAIsBody(){return activeVehicleTopology==2;}
bool activeCanBIsChassis(){return activeVehicleTopology==2 || activeVehicleTopology==3;}
bool gateAPActive=true,dasAutopilotStateValid=true;uint8_t dasAutopilotState4=3,gear118Raw=4,activeTurn=0,activeTurnSignalVariant=1;
uint32_t lastDASStatusMillis=100,gear118Ms=100;
struct{bool vehicleSpeedValid=true;uint32_t lastVehicleSpeedMs=100;uint16_t vehicleSpeedRaw=1000;}nagCtx;
struct{uint8_t pendingDir=0;}blinkerTxRequestState;
std::recursive_mutex auditCritical;std::mutex txMutex;
std::mutex phaseMutex;std::condition_variable phaseChanged;
std::atomic<bool> prepared{false},allowSend{false},cancelStarted{false},cancelReturned{false},cancelTryingBarrier{false},lateSend{false};
thread_local bool cancelThread=false;
static void (*afterUnlock)(int*)=nullptr;
void portENTER_CRITICAL(int*){auditCritical.lock();}
void portEXIT_CRITICAL(int*m){auditCritical.unlock();if(afterUnlock)afterUnlock(m);}

int xSemaphoreTake(int,uint32_t timeout){
 ++barrierTakes;if(cancelThread){cancelTryingBarrier=true;phaseChanged.notify_all();}
 if(timeout==0){if(!txMutex.try_lock())return 0;}else txMutex.lock();held=true;return 1;
}
void xSemaphoreGive(int){assert(held);held=false;txMutex.unlock();}

uint32_t millis(){return now;}bool canUsbPassive(){return passive;}
bool canUsbTxHeld(){return passive;}
bool canTasksStopping=false;bool p4CanAllRunning(){return ready;}
uint8_t p4CanBusB(){return 1;}bool twaiNonSummonAdmissionOpen(){return admission;}
void vTaskDelay(int){}
using TaskHandle_t=void*;
constexpr uint32_t portMAX_DELAY=UINT32_MAX;
struct LightingTaskStopped{};
static TaskHandle_t currentWorker=reinterpret_cast<TaskHandle_t>(uintptr_t(1));
static uint32_t pendingNotifications=0,notificationCount=0;
static std::vector<uint32_t> workerWaits;
static void (*workerWaitHook)(uint32_t)=nullptr;
TaskHandle_t xTaskGetCurrentTaskHandle(){return currentWorker;}
void xTaskNotifyGive(TaskHandle_t worker){assert(worker==currentWorker&&!held);++pendingNotifications;++notificationCount;}
uint32_t ulTaskNotifyTake(int clear,uint32_t timeout){
 assert(!held);workerWaits.push_back(timeout);
 if(workerWaitHook)workerWaitHook(timeout);
 else if(timeout==portMAX_DELAY&&!pendingNotifications)throw LightingTaskStopped{};
 uint32_t count=pendingNotifications;if(clear)pendingNotifications=0;
 if(!count&&timeout!=portMAX_DELAY)now+=timeout;
 return count;
}

struct CanFrame{uint32_t can_id=0;uint8_t can_dlc=0,bus=0,data[8]={};};
std::vector<CanFrame> sent;bool txSuccess=true;
struct can_frame{uint32_t can_id=0;uint8_t can_dlc=0,data[8]={};};
struct twai_message_t{uint32_t identifier=0;uint8_t data_length_code=0,data[8]={};};
struct MCP2515{enum ERROR{ERROR_OK,ERROR_FAIL};};
constexpr int CAN_TX_TRACE_SOURCE_DEFAULT=0;
uint32_t mcpTxOk=0,mcpTxFail=0;uint8_t mcpTxFailConsecutive=0;
void canATraceRecordTx(const can_frame*,int,MCP2515::ERROR,int){}
void canBTraceRecordTx(const twai_message_t*,int,int){}
struct{MCP2515::ERROR sendMessage(const can_frame*f){assert(held);if(cancelReturned)lateSend=true;CanFrame out;out.can_id=f->can_id;out.can_dlc=f->can_dlc;out.bus=0;memcpy(out.data,f->data,f->can_dlc);sent.push_back(out);return txSuccess?MCP2515::ERROR_OK:MCP2515::ERROR_FAIL;}}Can_A;
int twai_transmit(const twai_message_t*f,int){assert(held);if(cancelReturned)lateSend=true;CanFrame out;out.can_id=f->identifier;out.can_dlc=f->data_length_code;out.bus=1;memcpy(out.data,f->data,f->data_length_code);sent.push_back(out);return txSuccess?ESP_OK:ESP_FAIL;}

uint32_t savedConfig=0;bool writeOk=true;
struct Preferences{bool begin(const char*,bool){return true;}uint32_t getUInt(const char*,uint32_t){return savedConfig;}size_t putUInt(const char*,uint32_t v){if(!writeOk)return 0;savedConfig=v;return 4;}void end(){}};
bool canMaintenanceActive(){return false;}
// xs-deep sender holds canTxBarrierMutex through final MCP enqueue.
#include "runtime_gate_pure.h"
#include "lighting_runtime.h"
struct String:std::string{using std::string::string;String(std::string s):std::string(s){}int toInt()const{return std::stoi(*this);}};
struct{std::map<std::string,String> params;int status=0;bool hasArg(const char*k){return params.count(k);}int args(){return (int)params.size();}String arg(const char*k){return params[k];}void send(int code,const char*,const String&){status=code;}}server;
struct JsonWriterArduino{JsonWriterArduino(String&){}void boolean(const char*,bool){}void u32(const char*,uint32_t){}void string(const char*,const char*){}void finish(){}void raw(const char*,const char*){}};
bool httpBoolArg(const char*k,bool &out){auto v=server.arg(k);if(v!="0"&&v!="1")return false;out=v=="1";return true;}
#include "lighting_web.h"
void fresh(){lastDASStatusMillis=gear118Ms=nagCtx.lastVehicleSpeedMs=now;}
void stalk(uint8_t push,uint8_t turn=0,uint8_t bus=0){uint8_t d[4]={0,0xc7,0xb0,0x31};d[1]|=push<<4;d[2]|=turn;d[0]=leftStalkChecksumPure(d,7);lightingObserve(bus,0x249,4,d,3,now);}
void dark(){uint8_t d[8]={};lightingObserve(0,0x3f5,8,d,3,now);}
void body(){uint8_t d[8]={0xf1,0x09,0x20,0xa1,0x42,0xa9,0x35,0};d[7]=teslaAdditiveChecksumPure(0x3e9,d);lightingObserve(0,0x3e9,8,d,3,now);}
void pedal(bool pressed,bool hard){uint8_t d[8]={};d[2]=pressed?2:0;d[3]=hard?81:0;lightingObserve(1,0x39d,5,d,3,now);}
void reset(){lightingWorkerHandle=nullptr;lightingCleanupArmed=false;lightingCleanupMs=0;pendingNotifications=notificationCount=0;barrierTakes=0;workerWaits.clear();workerWaitHook=nullptr;lightingState={};sent.clear();now=100;fresh();gateAPActive=true;lightingPermission=false;lightingBrakeMode=0;lightingHighStrobePermission=lightingRearFogPermission=false;canTxAdministrativeHold=false;activeTurnSignalVariant=1;txSuccess=ready=true;passive=false;activeTurn=0;canTxBarrierState.epoch=3;activeVehicleProfile=3;activeVehicleTopology=2;lightingTaskReady=true;barrierOpen=true;twaiReady=true;admission=true;}
void rawStalk(uint8_t dir,uint8_t counter){uint8_t d[4]={0,uint8_t(0xc0u|(dir<<4)|counter),0xb0,0x31};d[0]=leftStalkChecksumPure(d,counter);lightingObserve(0,0x249,4,d,3,now);}
void scroll(bool held,uint8_t mux=1,uint8_t bus=0){uint8_t d[8]={mux,uint8_t(held?0x20:0),uint8_t(held?0x3f:0),0,0,0,0,0x80};lightingObserve(bus,0x3c2,8,d,3,now);}
void fogTemplate(){uint8_t d[8]={0x54,0x23,0x11,0x87,0x42,0x98,0xba,0xdc};lightingObserve(0,0x273,8,d,3,now);}
void armHigh(){rawStalk(0,0);for(uint8_t i=0;i<3;i++){now+=100;rawStalk(1,2*i+1);if(i<2){now+=100;rawStalk(0,2*i+2);}}}
static void runWorkerUntilIdle(){try{lightingTask(nullptr);assert(false);}catch(const LightingTaskStopped&){} }
static unsigned waitPhase=0;
static void disableAfterActiveWait(uint32_t timeout){
 if(waitPhase++==0){assert(timeout==5);assert(lightingSettingsSave(false,0));}
 else{assert(timeout==portMAX_DELAY);throw LightingTaskStopped{};}
}
static void activateAtIdleBoundary(uint32_t timeout){
 if(waitPhase==0){assert(timeout==portMAX_DELAY);++waitPhase;assert(lightingSettingsSave(true,0));assert(pendingNotifications>0);}
 else if(waitPhase==1){assert(timeout==5);++waitPhase;assert(lightingSettingsSave(false,0));}
 else{assert(timeout==portMAX_DELAY);throw LightingTaskStopped{};}
}

static void pausePrepared(int*m){
 if(m==&lightingSettingsMux&&lightingState.strobe.highAttempted){
  afterUnlock=nullptr;prepared=true;phaseChanged.notify_all();
  std::unique_lock<std::mutex> lock(phaseMutex);
  if(!phaseChanged.wait_for(lock,std::chrono::seconds(5),[]{return allowSend.load();}))std::abort();
 }
}
static void onTemplate(){uint8_t d[8]={0x54,0x23,0x91,0x87,0x42,0x98,0xba,0xdc};lightingObserve(0,0x273,8,d,3,now);}
static int failures=0;
static void check(bool pass,const char*name){printf("%s %s\n",pass?"PASS":"FAIL",name);if(!pass)++failures;}
int main(){
 reset();assert(lightingSettingsSave(false,0,true,false));armHigh();afterUnlock=pausePrepared;
 std::thread worker([]{lightingService();});
 {std::unique_lock<std::mutex> lock(phaseMutex);assert(phaseChanged.wait_for(lock,std::chrono::seconds(5),[]{return prepared.load();}));}
 std::thread driver([]{cancelThread=true;cancelStarted=true;rawStalk(2,11);cancelReturned=true;phaseChanged.notify_all();});
 {std::unique_lock<std::mutex> lock(phaseMutex);assert(phaseChanged.wait_for(lock,std::chrono::seconds(5),[]{return cancelReturned.load()||cancelTryingBarrier.load();}));}
 allowSend=true;phaseChanged.notify_all();worker.join();driver.join();
 const auto n=sent.size();lightingService();
 check(cancelReturned&&!lateSend&&sent.size()==n&&!lightingState.strobe.high.armed,
  "B1 cancellation completes before any subsequent enqueue; already committed frame is not retractable");
 cancelReturned=false;
 for(bool originallyOn:{false,true}){
  reset();assert(lightingSettingsSave(false,0,false,true));
  if(originallyOn)onTemplate();else fogTemplate();scroll(false);scroll(true);
  for(unsigned i=0;i<40;++i){if(i)now+=100;if(originallyOn)onTemplate();else fogTemplate();lightingService();}
  check(sent.size()==40&&((sent.back().data[2]&0x80u)!=0u)==originallyOn,
   originallyOn?"B2 originally ON restored after 20 cycles":"B2 originally OFF restored after 20 cycles");
 }
 reset();assert(lightingSettingsSave(false,0,false,true));onTemplate();scroll(false);scroll(true);lightingService();
 check((sent.back().data[2]&0x80u)==0u,"B2 first edge toggles an originally ON request");assert(lightingSettingsSave(false,0));now+=100;lightingService();
 check((sent.back().data[2]&0x80u)!=0u,"B2 OFF restores original ON request instead of forcing dark");
 reset();assert(lightingSettingsSave(false,0,false,true));fogTemplate();scroll(false);scroll(true);lightingService();
 uint8_t driverRequest[8]={0x55,0x23,0x91,0x87,0x42,0x98,0xba,0xdc};lightingObserve(0,0x273,8,driverRequest,3,now);auto count=sent.size();now+=100;lightingService();
 check(sent.size()==count&&lightingState.strobe.fogEdges==0,"B2 distinguishable driver request change cancels burst");
 reset();assert(lightingSettingsSave(false,0,false,true));scroll(false);scroll(true);lightingService();
 check(sent.empty(),"B2 no fresh original template means no burst");
 return failures?1:0;
}
