#include <IOKit/IOLib.h>
#include <IOKit/IOUserClient.h>
#include <IOKit/acpi/IOACPIPlatformDevice.h>
#include <libkern/c++/OSData.h>
#include <libkern/c++/OSDictionary.h>
#include <IOKit/IOTimerEventSource.h>
#include <IOKit/IOWorkLoop.h>
#include <IOKit/IOLocks.h>
static void micro(unsigned n){IODelay(n);}
#include "pm.h"
#include <libkern/c++/OSNumber.h>
extern "C" int rdmsr64_carefully(uint32_t,uint64_t *);
static bool cool(int maxC) {
    uint64_t v=0,t=0;
    if(rdmsr64_carefully(0x1b1,&v)||rdmsr64_carefully(0x1a2,&t))return false;
    int top=(t>>16)&255;
    int temp=top-int((v>>16)&127);
    return top==100 && (v&0x80000015)==0x80000000 && temp>0 && temp<maxC;
}
#include "fan.h"
class SB1ECRead final : public IOService {
    OSDeclareDefaultStructors(SB1ECRead)
    IOLock *guard=nullptr;
    IOTimerEventSource *timer=nullptr;
    IOWorkLoop *loop=nullptr;
    bool manual=false;
    unsigned lease=0;
    IOReturn managed(unsigned target){
        if(!timer||!IOLockTryLock(guard))return kIOReturnBusy;
        U8 v[16]={};
        bool ok=false;
        if(!target) {
            ok=automatic();
            manual=!ok;lease=ok?0:1;
            if(!ok)timer->setTimeoutMS(500);
        }else if((sample(v)||(IOSleep(12),sample(v)))&&v[4]==0 && (target==1 || (allowed(v,target)&&cool(80)))
             && timer->setTimeoutMS(1000)==kIOReturnSuccess) {
            lease=4;manual=target!=1;
            ok=manual?(v[5]==1&&be(v+6)==target?true:setRPM(target)):
                (v[5]==2?true:modeRequest(0x22,2));
            if(!ok){
                // A lost acknowledgement may hide a successful operation.
                IOSleep(15);
                ok=sample(v)&&v[4]==0&&((target==1&&v[5]==2)||
                   (target!=1&&v[5]==1&&be(v+6)==target));
                if(!ok){lease=1;automatic();}
            }
        }
        IOLockUnlock(guard);
        return ok?kIOReturnSuccess:kIOReturnIOError;
    }
    static void monitor(OSObject *owner,IOTimerEventSource *source){
        auto self=OSDynamicCast(SB1ECRead,owner);
        if(!self || self->isInactive())return;
        IOLockLock(self->guard);
        if(self->lease) {
            if(--self->lease==0 || (self->manual&&!cool(82)) || source->setTimeoutMS(1000)!=kIOReturnSuccess) {
                self->lease=automatic()?0:1;
                self->manual=false;
                if(self->lease)source->setTimeoutMS(500);
            }
        }else if(self->manual) {
            if(!cool(82) || source->setTimeoutMS(1000)!=kIOReturnSuccess) {
                self->manual=!automatic();
                if(self->manual)source->setTimeoutMS(500);
            }
        }
        IOLockUnlock(self->guard);
    }
    IOReturn command(int which,unsigned rpm){
        if(!IOLockTryLock(guard))return kIOReturnBusy;
        if(lease && which!=0){IOLockUnlock(guard);return kIOReturnBusy;}
        U8 v[16]={};
        IOReturn ret=kIOReturnIOError;
        if(sample(v)){
            if(v[4]!=0)ret=kIOReturnNotPermitted;
            else if(which==1 && (!allowed(v,rpm) || !cool(80)))ret=kIOReturnBadArgument;
            else if(which==3 && !cool(55))ret=kIOReturnNotReady;
            else if(which==1 && (!timer||timer->setTimeoutMS(1000)!=kIOReturnSuccess))ret=kIOReturnNotReady;
            else {
                bool ok=false;
                if(which==0){ok=automatic();if(ok)lease=0;}
                if(which==1)ok=setRPM(rpm);
                if(which==2)ok=modeRequest(0x22,2);
                if(which==3){
                    bool stopped=modeRequest(0x23,3);
                    for(int i=0;stopped&&i<30&&cool(60);i++)IOSleep(100);
                    bool back=automatic();
                    ok=back&&stopped;
                    if(!back)modeRequest(0x22,2);
                }
                if(which==1 && !ok && !automatic())modeRequest(0x22,2);
                if(ok || which==1 || which==3)manual=which==1&&ok;
                if(ok)ret=kIOReturnSuccess;
            }
        }
        IOLockUnlock(guard);
        return ret;
    }
    bool inspect(bool restore,const char *key) {
        U8 rec[16]={};
        IOLockLock(guard);
        rec[14]=rPort(0x104);
        bool valid=identity(rec)&&getByte(0x4e,rec+4)&&rec[4]<=1;
        if(valid && restore && rec[4]==0){
            U8 fan=255;
            valid=getFan(2,&fan,1) && fan!=1 && fan!=2 && goCustomer();
            rec[15]=valid ? 1:2;
        }
        bool ok=valid && sample(rec);
        if(!ok&&!restore){IOSleep(12);ok=sample(rec);}
        if(!ok)rec[15]|=128;
        setProperty(key,rec,sizeof(rec));
        IOLockUnlock(guard);
        return ok && (!restore || rec[4]==1);
    }
public:
    bool start(IOService *p) override {
        if (!OSDynamicCast(IOACPIPlatformDevice,p) || !IOService::start(p)) return false;
        guard=IOLockAlloc();
        if(!guard)return false;

        loop=IOWorkLoop::workLoop();
        if(loop)timer=IOTimerEventSource::timerEventSource(this,monitor);
        if(timer && loop->addEventSource(timer)!=kIOReturnSuccess){timer->release();timer=nullptr;}
        if(timer)setProperty("BookFanVersion",2,32);
        registerService();
        return true;
    }
    void stop(IOService *p) override {
        if(timer){timer->cancelTimeout();loop->removeEventSource(timer);}
        if(guard){
            IOLockLock(guard);
            if(manual||lease)automatic();
            manual=false;
            IOLockUnlock(guard);
        }
        IOService::stop(p);
    }
    void free() override {
        if(timer)timer->release();
        if(loop)loop->release();
        if(guard) IOLockFree(guard);
        IOService::free();
    }
    IOReturn setProperties(OSObject *input) override {
        if (IOUserClient::clientHasPrivilege(current_task(),kIOClientPrivilegeAdministrator)
            != kIOReturnSuccess) return kIOReturnNotPrivileged;
        auto dict=OSDynamicCast(OSDictionary,input);
        if(!dict||dict->getCount()!=1||isInactive())return kIOReturnBadArgument;
        auto goal=OSDynamicCast(OSNumber,dict->getObject("BookFan"));
        if(goal && goal->unsigned64BitValue()<=9000)return managed(goal->unsigned32BitValue());
        if(dict->getObject("SB1FanFull")==kOSBooleanTrue)return command(2,0);
        if(dict->getObject("SB1FanAuto")==kOSBooleanTrue)return command(0,0);
        if(dict->getObject("SB1FanStopTest")==kOSBooleanTrue)return command(3,0);
        auto rpm=OSDynamicCast(OSNumber,dict->getObject("SB1FanRPM"));
        if(rpm && rpm->unsigned64BitValue()<=9000)return command(1,rpm->unsigned32BitValue());
        if(dict->getObject("SB1CheckMode")==kOSBooleanTrue || dict->getObject("SB1EndTest")==kOSBooleanTrue)
            return inspect(dict->getObject("SB1EndTest")==kOSBooleanTrue,"SB1TrialMode") ? kIOReturnSuccess:kIOReturnIOError;
        if(dict->getObject("SB1ReadEC")!=kOSBooleanTrue)
            return kIOReturnBadArgument;
        auto acpi=OSDynamicCast(IOACPIPlatformDevice,getProvider());
        if(!acpi || isInactive())return kIOReturnNotReady;
        OSObject *out=nullptr;
        auto status=acpi->evaluateObject("ZRDS",&out);
        if(status==kIOReturnSuccess){
            auto data=OSDynamicCast(OSData,out);
            if(!data || data->getLength()!=16 || !setProperty("SB1ECBytes",data))
                status=kIOReturnNotReady;
        }
        if(out)out->release();
        return status;
    }
};
OSDefineMetaClassAndStructors(SB1ECRead,IOService)


