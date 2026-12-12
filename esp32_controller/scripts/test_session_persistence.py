#!/usr/bin/env python3
"""Execute the production storage consumer with fault-injecting host stubs."""
import os
from pathlib import Path
import subprocess
import tempfile

root=Path(__file__).resolve().parents[1]
source=(root/'src/controller.cpp').read_text()
worker=source[source.index('void DryerController::processPersistence('):source.index('\nbool DryerController::canStartHeating()')]
can_start=source[source.index('bool DryerController::canStartHeating()'):source.index('\nbool DryerController::start(bool')]
stop=source[source.index('void DryerController::stop('):source.index('bool DryerController::startAutotune(')]
schedule=source[source.index('bool DryerController::setSchedule('):source.index('\nvoid DryerController::setKeepDry(')]
recover_sequence=source[source.index('  uint32_t refreshStoredSessionHeaders('):source.index('\n}\n\nDryerController::DryerController()')]
lifecycle=source[source.index('bool DryerController::start(bool'):source.index('void DryerController::stop(')]
lifecycle+=source[source.index('bool DryerController::pauseDrying()'):source.index('void DryerController::appendRunStatus(')]
lifecycle+=source[source.index('bool DryerController::updateProfile('):source.index('bool DryerController::updateProfileBehavior(')]
lifecycle+=source[source.index('bool DryerController::setTarget('):source.index('bool DryerController::previewLedMode(')]
# Exercise the actual accounting portion of the one-second controller tick.
accounting=source[source.index('    if (out.fan || mode_ == ControllerMode::Drying)'):source.index('      if (!reached_ && temperatureTenthsC_')]
preamble=r'''
#include <cassert>
#include <ctime>
#include <cstdint>
#include <cstddef>
#include <cstring>
#include <string>
#include <vector>
#include <map>
#include <algorithm>
#include <functional>
#include <iostream>
#include "session_save_queue.h"
#include "run_state.h"
struct String:std::string {
 using std::string::string;
 String(const std::string&s):std::string(s){}
 bool isEmpty()const{return empty();}
};
namespace led_patterns {constexpr int kMaximumMode=9;}
void copyName(char*out,const char*in){strcpy(out,in);}
uint32_t checksumBytes(const uint8_t *p,size_t n){uint32_t x=0;while(n--)x=x*31+*p++;return x;}
using SemaphoreHandle_t=int;
using std::min;
#define F(x) x
constexpr int FILE_WRITE=1, portMAX_DELAY=0;
int lockDepth=0;
uint32_t clockMs=100;
std::function<void()> onYield;
uint32_t millis(){ return clockMs; }
void delay(int n){clockMs+=n; assert(lockDepth==0); if(onYield) onYield();}
void xSemaphoreTakeRecursive(int,int){assert(lockDepth==0);++lockDepth;}
void xSemaphoreGiveRecursive(int){assert(lockDepth==1);--lockDepth;}
std::map<String,std::vector<uint8_t>> files,nvs;
bool failWrite=false,failRename=false,failNvs=false;
unsigned renames=0;
struct File {
 String path; bool valid=false;
 explicit operator bool() const{return valid;}
 size_t write(const uint8_t *p,size_t n){
  assert(lockDepth==0); if(failWrite){failWrite=false;return 0;}
  files[path].insert(files[path].end(),p,p+n);return n;
 }
 void flush(){assert(lockDepth==0);}
 void close(){assert(lockDepth==0);valid=false;}
};
struct FS {
 File open(const String &p,int){assert(lockDepth==0); files[p].clear();return {p,true};}
 bool rename(const String&a,const String&b){assert(lockDepth==0);if(failRename){failRename=false;return false;}++renames;files[b]=files[a];files.erase(a);return true;}
 void remove(const String&p){assert(lockDepth==0);files.erase(p);}
} LittleFS;
struct Preferences {
 bool begin(const char*,bool){assert(lockDepth==0);return true;}
 size_t putBytes(const char*k,const void*p,size_t n){
  assert(lockDepth==0);if(failNvs){failNvs=false;return 0;}
  auto *b=static_cast<const uint8_t*>(p);nvs[k]={b,b+n};return n;
 }
 size_t putUInt(const char*k,uint32_t n){return putBytes(k,&n,sizeof(n));}
 size_t putUChar(const char*k,uint8_t n){return putBytes(k,&n,sizeof(n));}
 void end(){assert(lockDepth==0);}
};
struct StoredSessionHeader {uint32_t sequence=0;uint16_t sampleCount=0;};
struct HistorySample {uint32_t value=0;};
struct SessionSummary {uint32_t value=0;};
constexpr size_t kHistorySamples=720,kSessionSummaryCount=12,kStoredSessionSlots=5;
struct SessionSaveJob {
 runs::Timeline timeline{};
 StoredSessionHeader header{};HistorySample samples[720]{};
 uint32_t insights=0;SessionSummary summaries[12]{};
 size_t summaryCount=0;bool hasTrace=false;bool traceStored=false;
};
session_save::Queue<SessionSaveJob,2> sessionSaves;
bool completionDirty=false;
uint32_t persistenceRetryAfterMs=0,sessionSavesCompleted=0,sessionSaveFailures=0,lastSessionSaveMs=0;
StoredSessionHeader storedSessionHeaders[5]{};
bool storedSessionHeaderValid[5]{};
String storedSessionPath(uint8_t slot){return "/session-"+std::to_string(slot)+".bin";}
bool readStoredHeader(uint8_t slot, StoredSessionHeader &header) {
 const auto file = files.find(storedSessionPath(slot));
 if (file == files.end() || file->second.size() < sizeof(header)) return false;
 memcpy(&header, file->second.data(), sizeof(header));
 return true;
}
class DryerController {
 public:
 enum class ControllerMode { Standby, Delayed, Drying, KeepDry, Autotune, Fault, Paused };
 runs::Checkpoint recovery_{};
 static constexpr size_t kProfileCount = 8;
 ControllerMode mode_ = ControllerMode::Standby;
 struct { bool online = false; uint32_t receivedAtMs = 0; uint8_t flags = 0, faultCode = 0; } telemetry_;
 struct Profile{char name[16]{};uint8_t targetC=60,durationHours=8,ledMode=1;};
 struct { uint8_t activeProfile = 0; uint32_t scheduledStartEpoch = 0; Profile profiles[8]; } settings_;
 uint8_t targetC_=60,durationHours_=5,ledMode_=1;
 int temperatureTenthsC_=400;
 uint32_t activeSeconds_=0,revision_=0,lastSecondMs_=0,uiActivityMs_=0,recentCount_=0;
 uint32_t writtenRevision_=0,lastCheckpointMs_=0,retryAt_=0;
 bool waitingForTarget_=false,runtimeChanged_=false,checkpointError_=false;
 bool hot=false,cooled=false;
 runs::Record lifetime_{};
 runs::Timeline events{};
 void mark(runs::Event kind,int value=0){events.add(clockMs,kind,value);}
 unsigned safetyActiveMask(){return 0;}
 bool beginSession(){++revision_;hot=true;return true;}
 bool start(bool=false);
 bool extendTimer(unsigned);
 bool pauseDrying();bool resumeDrying();bool recoverDrying();bool discardRecovery();
 void checkpoint(SemaphoreHandle_t);
 bool updateProfile(uint8_t,const String&,uint8_t,uint8_t,uint8_t);
 bool setDuration(uint8_t);bool setTarget(uint8_t);bool setLedMode(uint8_t);
 unsigned settingsSaves = 0, profileApplies = 0;
 bool running() const {
  return mode_ == ControllerMode::Paused || mode_ == ControllerMode::Drying || mode_ == ControllerMode::KeepDry ||
         mode_ == ControllerMode::Autotune;
 }
 void applyProfile() { ++profileApplies; }
 void saveSettings() { ++settingsSaves; }
 bool canStartHeating() const;
 bool canStartAutotune() const;
 void stop(uint8_t result=1);
 struct { bool active=false; int result=0; } autotune_;
 unsigned remainingSeconds_=0, selectedField_=0, smartDryStableSinceMs_=0;
 static constexpr int kFieldNone=0;
 void finishSession(uint8_t){assert(false);}
 void recordCompletion(int,uint32_t){assert(false);}
 void resetPid(){hot=false;}
 void beginFanCooldown(uint32_t){cooled=true;}
 bool setSchedule(uint32_t epochSeconds, int profile = -1);
 uint8_t completionReason_=3;
 uint32_t completionEpoch_=123,completionSequence_=1;
 void account(uint32_t elapsed, bool fan=false) {
  struct { bool fan; unsigned heaterDuty; } out{fan,0};
''' + accounting + r'''
  }
 }
 void processPersistence(SemaphoreHandle_t);
};
int makeJob(unsigned sequence,unsigned seed){
 int slot=sessionSaves.reserve();assert(slot>=0);
 auto &job=sessionSaves.payload(slot);job={};job.hasTrace=true;
 job.header.sequence=sequence;job.header.sampleCount=720;
 for(unsigned i=0;i<720;++i)job.samples[i].value=seed+i;
 job.insights=seed;job.summaryCount=1;job.summaries[0].value=seed;
 sessionSaves.publish(slot);return slot;
}
uint32_t nvsUInt(const char*k){uint32_t n;assert(nvs[k].size()==4);memcpy(&n,nvs[k].data(),4);return n;}
'''
tests=r'''
int main(){
 DryerController c;
 makeJob(1,1000);
 int second=-1;
 completionDirty=true;
 onYield=[&]{if(second<0){second=makeJob(2,2000);c.completionSequence_=2;completionDirty=true;}};
 c.processPersistence(1);
 assert(lockDepth==0&&sessionSavesCompleted==1&&sessionSaves.pending()==1&&completionDirty);
 assert(storedSessionHeaderValid[0]&&storedSessionHeaders[0].sequence==1);
 assert(files["/session-0.bin"].size()==sizeof(StoredSessionHeader)+720*sizeof(HistorySample));
 HistorySample last{};memcpy(&last,files["/session-0.bin"].data()+sizeof(StoredSessionHeader)+719*sizeof(HistorySample),sizeof(last));assert(last.value==1719);
 assert(nvsUInt("complete-seq")==1);
 onYield={};c.processPersistence(1);
 assert(sessionSavesCompleted==2&&sessionSaves.pending()==0&&!completionDirty&&nvsUInt("complete-seq")==2);
 // Partial write and rename failure preserve the old slot and retry intact.
 const auto old=files["/session-0.bin"];
 makeJob(6,6000);failWrite=true;c.processPersistence(1);
 assert(sessionSaveFailures==1&&sessionSaves.pending()==1&&files["/session-0.bin"]==old);
 c.processPersistence(1);assert(sessionSaveFailures==1); // Backoff.
 clockMs+=2001;failRename=true;c.processPersistence(1);
 assert(sessionSaveFailures==2&&files["/session-0.bin"]==old);
 clockMs+=2001;failNvs=true;c.processPersistence(1);
 assert(sessionSaveFailures==3&&sessionSaves.pending()==1);
 assert(storedSessionHeaders[0].sequence==6&&nvsUInt("session-seq")==2);
 // A reboot after rename and before NVS commit must continue at ID 7.
 assert(refreshStoredSessionHeaders(nvsUInt("session-seq"))==6);
 const auto renameCount=renames;
 clockMs+=2001;c.processPersistence(1);
 assert(sessionSaves.pending()==0&&sessionSavesCompleted==3&&nvsUInt("session-seq")==6);
 assert(renames==renameCount);
 assert(storedSessionHeaders[0].sequence==6&&nvsUInt("insights-v1")==6000);
 // Completion without a trace still persists and retries.
 completionDirty=true;c.completionSequence_=3;failNvs=true;c.processPersistence(1);
 assert(completionDirty);clockMs+=2001;c.processPersistence(1);
 assert(!completionDirty&&nvsUInt("complete-seq")==3&&lockDepth==0);
 using Mode = DryerController::ControllerMode;
 for (auto mode : {Mode::Drying, Mode::KeepDry, Mode::Autotune, Mode::Paused, Mode::Fault}) {
  c.mode_ = mode;
  assert(!c.setSchedule(500, 3));
  assert(c.settings_.activeProfile == 0 && c.settings_.scheduledStartEpoch == 0);
  assert(c.setSchedule(0) && c.mode_ == mode);
 }
 c.mode_ = Mode::Standby;
 assert(c.setSchedule(500, 3) && c.mode_ == Mode::Delayed);
 assert(c.settings_.activeProfile == 3 && c.settings_.scheduledStartEpoch == 500);
 assert(c.profileApplies == 1 && c.setSchedule(0) && c.mode_ == Mode::Standby);
 c.telemetry_ = {true, clockMs - 250, 1, 0};
 assert(c.canStartAutotune());
 assert(c.setSchedule(500));
 assert(c.canStartHeating() && !c.canStartAutotune());
 const auto beforeStop = c.settingsSaves;
 c.stop();
 assert(c.mode_ == Mode::Standby && c.settings_.scheduledStartEpoch == 0);
 assert(c.settingsSaves == beforeStop + 1 && c.canStartAutotune());
 c.stop();
 assert(c.settingsSaves == beforeStop + 1);
 assert(c.canStartHeating());
 --c.telemetry_.receivedAtMs;
 assert(!c.canStartHeating());
 c.telemetry_.receivedAtMs = clockMs;
 c.telemetry_.faultCode = 1;
 assert(!c.canStartHeating());
 c.telemetry_.faultCode = 0;
 c.mode_ = Mode::Fault;
 assert(!c.canStartHeating());
 c.mode_=Mode::Standby;
 assert(c.start() && c.extendTimer(30) && c.remainingSeconds_==19800);
 assert(c.updateProfile(c.settings_.activeProfile,"PETG renamed",60,8,2));
 assert(c.durationHours_==5 && c.remainingSeconds_==19800 && c.ledMode_==2);
 c.lifetime_.drying=100;
 c.account(7);
 assert(c.activeSeconds_==7 && c.lifetime_.drying==107);
 c.cooled=false;
 assert(c.pauseDrying() && !c.hot && c.cooled && !c.start() && !c.extendTimer(30));
 assert(!c.setSchedule(10000) && !c.setDuration(2));
 c.account(12,true);
 assert(c.activeSeconds_==7 && c.lifetime_.drying==107 && c.lifetime_.fan==12);
 failNvs=true;c.checkpoint(1);assert(c.checkpointError_);
 clockMs+=10001;c.checkpoint(1);assert(!c.checkpointError_);
 runs::Record snapshot{};
 assert(nvs["runtime-v1"].size()==sizeof(snapshot));
 memcpy(&snapshot,nvs["runtime-v1"].data(),sizeof(snapshot));
 assert(snapshot.drying==107);
 assert(snapshot.run.usable() && snapshot.run.remaining==19800);
 assert(!c.resumeDrying());
 c.telemetry_.receivedAtMs=clockMs;
 assert(c.resumeDrying() && c.remainingSeconds_==19800);
 c.account(3);
 assert(c.activeSeconds_==10 && c.lifetime_.drying==110);
 DryerController reboot;
 reboot.lifetime_=snapshot;
 reboot.recovery_=snapshot.run;
 assert(!reboot.recoverDrying() && reboot.recovery_.valid);
 reboot.telemetry_=c.telemetry_;
 assert(!reboot.start() && !reboot.canStartAutotune() && !reboot.setSchedule(500));
 assert(reboot.recoverDrying() && reboot.remainingSeconds_==19800 && !reboot.recovery_.valid);
 assert(!reboot.recoverDrying());
 reboot.account(2);
 assert(reboot.lifetime_.drying==109);
 std::cout<<"PASS: lifetime drying, paused fan, resume and persisted recovery"<<std::endl;
 assert(!runs::expired(559,500)&&runs::expired(560,500)&&!runs::expired(490,500));
 snapshot.run.target=100;assert(!snapshot.run.usable());
 for(int i=0;i<80;i++)c.mark(runs::Target,i);
 assert(c.events.count==32&&c.events.points[31].value==79);
 std::cout<<"PASS: timer edits, pause, recovery, checkpoint retry, expiry and timeline"<<std::endl;
 std::cout<<"PASS: production writer releases control lock, saves full trace, protects snapshots, retries partial/rename/NVS failures, preserves newer completion\n";
}
'''
with tempfile.TemporaryDirectory(prefix='sunlu-persistence-') as tmp:
 p=Path(tmp)/'test.cpp';p.write_text(preamble+recover_sequence+worker+can_start+schedule+stop+lifecycle+tests)
 exe=Path(tmp)/'test'
 subprocess.run([os.environ.get('CXX', 'c++'),'-std=c++17','-fsanitize=address,undefined','-g','-I',str(root/'src'),str(p),'-o',str(exe)],check=True)
 subprocess.run([str(exe)],check=True)
