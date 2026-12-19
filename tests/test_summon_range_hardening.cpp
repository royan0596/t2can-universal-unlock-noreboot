#include <cassert>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <map>
#include <string>
#include "summon_range_unlock_pure.h"
using portMUX_TYPE=int;using esp_err_t=int;
constexpr uint32_t portMAX_DELAY=UINT32_MAX;
constexpr int portMUX_INITIALIZER_UNLOCKED=0,pdTRUE=1,ESP_OK=0,ESP_ERR_TIMEOUT=0x107,ESP_ERR_INVALID_STATE=0x103;
constexpr uint8_t CAN_TX_FRESH_VH=2;constexpr int CAN_TX_TRACE_SOURCE_DEFAULT=0;
int canTxBarrierMutex=1;bool held=false,busy=false;
bool canTxAdministrativeHold=false,twaiReady=true,passive=false;
uint8_t activeVehicleProfile=3,activeVehicleTopology=2;
bool vehicleProfileTopologyValid(uint8_t,uint8_t){return true;}
bool activeCanBIsChassis(){return true;}
bool activeProfileIsYl(){return false;}
bool transitionHeld=false,maintenance=false,canTasksStopping=false;
bool canUsbPassive(){return passive;}
bool canUsbTxHeld(){return passive||transitionHeld;}
bool canMaintenanceActive(){return maintenance;}

uint32_t now=1000;uint32_t millis(){return now;}
struct Barrier{uint32_t epoch=3;uint8_t freshMask=3;}canTxBarrierState;
bool canTxBarrierAllowsMaskedPure(const Barrier&s,uint32_t e,uint8_t mask){return s.epoch==e&&(s.freshMask&mask)==mask;}
void portENTER_CRITICAL(int*){}void portEXIT_CRITICAL(int*){}
int xSemaphoreTake(int,int){if(held||busy)return 0;held=true;return pdTRUE;}
void xSemaphoreGive(int){assert(held);held=false;}
struct twai_message_t{uint32_t identifier=0;bool extd=false,rtr=false;uint8_t data_length_code=0,data[8]={};uint32_t flags=0;};
unsigned sent=0;uint8_t last[8]={};int txResult=ESP_OK;bool lastSruTag=false;
esp_err_t twai_transmit(const twai_message_t*m,int){
  assert(held);assert(m->identifier==0x3DB&&m->data_length_code==8);
  lastSruTag=true;if(txResult!=ESP_OK)return txResult;
  ++sent;memcpy(last,m->data,8);return ESP_OK;
}
void canBTraceRecordTx(const twai_message_t*,int,int){}
std::map<std::string,bool> nvs;bool writeOk=true;
struct Preferences{
  bool begin(const char*n,bool){assert(std::string(n)=="summon");return true;}
  bool getBool(const char*k,bool d){return nvs.count(k)?nvs[k]:d;}
  size_t putBool(const char*k,bool v){if(!writeOk)return 0;nvs[k]=v;return sizeof(bool);}
  void end(){}
};
std::map<std::string,int64_t> numbers;std::map<std::string,bool> bools;
struct JsonWriterArduino{
  void beginObject(const char*){}void endObject(){}
  void boolean(const char*k,bool v){bools[k]=v;}
  void u32(const char*k,uint32_t v){numbers[k]=v;}
  void i32(const char*k,int32_t v){numbers[k]=v;}
  void fixed(const char*k,int32_t v,uint8_t){numbers[k]=v;}
};
static void (*beforeTransmit)()=nullptr;
void auditBeforeTransmit(){if(beforeTransmit){auto f=beforeTransmit;beforeTransmit=nullptr;f();}}
#include "sru_instrumented.h"

static void pack(uint8_t d[8],int32_t lat,int32_t lon,uint8_t tail){
  const uint64_t v=((uint64_t)((uint32_t)lat&0x0FFFFFFFu))|((uint64_t)((uint32_t)lon&0x1FFFFFFFu)<<28)|((uint64_t)(tail&0x7Fu)<<57);
  for(int i=0;i<8;i++)d[i]=(uint8_t)(v>>(8*i));
}
static twai_message_t frame(uint32_t id,const uint8_t d[8]){
  twai_message_t f;f.identifier=id;f.data_length_code=8;memcpy(f.data,d,8);return f;
}

static int failures=0;
static void check(bool pass,const char*name){printf("%s %s\n",pass?"PASS":"FAIL",name);if(!pass)++failures;}
static void evidence(){uint8_t car[8],phone[8];pack(car,31000000,121000000,0x2A);pack(phone,39000000,116000000,0x55);sruObserveLocation(frame(0x309,car),now);sruObservePhone(frame(0x3DB,phone),now);}
int main(){
 assert(sruSave(true));evidence();assert(sent==1);
 auto n=sent;now+=100;beforeTransmit=[](){assert(sruSave(false));};sruTick();
 check(!sruEnabled&&sent==n,"B3 OFF committed after preparation blocks old decision");
 assert(sruSave(true));evidence();n=sent;now+=100;
 beforeTransmit=[](){assert(sruSave(false));assert(sruSave(true));};sruTick();
 check(sent==n,"B3 OFF/ON generation never revalidates old prepared decision");
 evidence();n=sent;++canTxBarrierState.epoch;canTxBarrierState.freshMask=0;now+=100;sruTick();
 check(sent==n,"B4 recovery without physical freshness stays closed");
 canTxBarrierState.freshMask=3;now+=100;sruTick();
 check(sent==n,"B4 unrelated fresh traffic cannot resurrect cached evidence");
 uint8_t car[8];pack(car,31000000,121000000,0x2A);sruObserveLocation(frame(0x309,car),now);now+=100;sruTick();
 check(sent==n,"B4 fresh location alone is insufficient after reset");
 evidence();check(sent==n+1,"B4 only fresh pair reacquires state after reset");
 n=sent;now+=100;beforeTransmit=[](){++canTxBarrierState.epoch;};sruTick();
 check(sent==n,"B4 recovery between prepare and admission rejects old epoch");
 evidence();n=sent;now+=100;transitionHeld=true;sruTick();transitionHeld=false;
 check(sent==n,"USB transition hold rejects enqueue");
 now+=100;maintenance=true;sruTick();maintenance=false;
 check(sent==n,"Maintenance rejects enqueue");
 now+=100;canTasksStopping=true;sruTick();canTasksStopping=false;
 check(sent==n,"Task stopping rejects enqueue");
 return failures?1:0;
}
