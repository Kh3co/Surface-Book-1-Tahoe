// Intel 332991-002EN sections 3.12, 7.72, 7.74, 7.78-80. Only 00:00.0, SKL-U.
// Test40: leased CPU and GPU controls, read-only thermal telemetry.
#include <IOKit/IOLib.h>
#include <IOKit/IOUserClient.h>
#include <IOKit/IOLocks.h>
#include <mach/mach_types.h>
#include <IOKit/IOService.h>
#include <IOKit/pci/IOPCIDevice.h>
#include <IOKit/IOMemoryDescriptor.h>
#include <libkern/c++/OSSerialize.h>
#include <libkern/c++/OSNumber.h>
#include "CPUTrial.hpp"
#include <IOKit/IOTimerEventSource.h>
#include <IOKit/IOWorkLoop.h>
#include "Policy.hpp"

class SB1GTStatus : public OSObject {
    OSDeclareDefaultStructors(SB1GTStatus)
    IOMemoryMap *page;
    UInt32 offset;
public:
    bool initPage(IOMemoryMap *mapping, UInt32 reg) {
        if (!OSObject::init()) return false;
        page=mapping;
        page->retain();
        offset=reg;
        return true;
    }
    bool serialize(OSSerialize *s) const override {
        // Single aligned read. The property owns the mapping even during teardown.
        const UInt32 status = *reinterpret_cast<volatile const UInt32 *>(page->getVirtualAddress()+offset);
        OSNumber *n = OSNumber::withNumber(status,32);
        if (!n) return false;
        const bool ok = n->serialize(s);
        n->release();
        return ok;
    }
    void free() override {
        if (page) page->release();
        OSObject::free();
    }
};
OSDefineMetaClassAndStructors(SB1GTStatus, OSObject)
static const struct { const char *name; UInt32 offset; } fields[] = {
    {"GTPerformanceStatus",0x948},{"GTLimitReasons",0x900},
    {"GTTemperature",0x980},{"GTMaxLimit",0x994},{"GTFrequencyCaps",0x998}
};

class SB1GTClock : public IOService {
    OSDeclareDefaultStructors(SB1GTClock)
    IOMemoryMap *control;
    IOLock *guard;
    #include "Lease.inc"
    void snapshot(const char *key) {
        // Thermal target, IA reasons, DTS, package limits, units, platform,
        // instantaneous ratio, package DTS, temperature interrupt settings.
        static const unsigned regs[]={0x1a2,0x64f,0x19c,0x610,0x606,0xce,0x198,0x1b1,0x1b2};
        uint64_t status[9]={};
        for(unsigned i=0;i<9;i++)
            if(!CPUTrial::read(regs[i],status[i]))status[i]=~0ULL;
        setProperty(key,status,sizeof(status));
    }
public:
    IOReturn setProperties(OSObject *properties) override {
        if (IOUserClient::clientHasPrivilege(current_task(),kIOClientPrivilegeAdministrator)
            != kIOReturnSuccess) return kIOReturnNotPrivileged;
        auto dict=OSDynamicCast(OSDictionary,properties);
        if (!dict || dict->getCount()!=1) return kIOReturnBadArgument;
        auto arg=OSDynamicCast(OSNumber,dict->getObject("BookClock"));
        if(arg && arg->unsigned64BitValue()<=0xffff) {
            if(!guard || !IOLockTryLock(guard))return kIOReturnBusy;
            IOReturn result=manage(arg->unsigned32BitValue());
            IOLockUnlock(guard);return result;
        }
        if(dict->getObject("SB1ReadThermal")==kOSBooleanTrue) {
            if(!guard || !IOLockTryLock(guard))return kIOReturnBusy;
            snapshot("SB1ThermalNow");
            IOLockUnlock(guard);
            return kIOReturnSuccess;
        }
        return kIOReturnUnsupported;
    }
    bool start(IOService *provider) override {
        auto pci = OSDynamicCast(IOPCIDevice,provider);
        if (!pci || pci->getBusNumber() || pci->getDeviceNumber() || pci->getFunctionNumber() ||
            pci->configRead32(0) != 0x19048086U) return false;
        const UInt64 addr = pci->configRead32(0x48) | (UInt64(pci->configRead32(0x4c)) << 32);
        if ((addr & 0x7fff) != 1 || (addr >> 39) || addr < 0x80000001ULL) return false;
        if (!IOService::start(provider)) return false;
        guard=IOLockAlloc();
        auto md=IOMemoryDescriptor::withPhysicalAddress((addr & ~0x7fffULL)+0x5000,4096,kIODirectionInOut);
        auto page=md ? md->map(kIOMapInhibitCache) : nullptr;
        if (md) md->release();
        bool ok=page && page->getVirtualAddress() && page->getLength()==4096;
        for (auto &f:fields) {
            if (!ok) break;
            auto status=new SB1GTStatus;
            ok=status && status->initPage(page,f.offset) && setProperty(f.name,status);
            if (status) status->release();
        }
        control=page;
        if (!ok || !guard) { IOService::stop(provider); return false; }
        loop=IOWorkLoop::workLoop();
        if(loop)timer=IOTimerEventSource::timerEventSource(this,expiry);
        if(timer && loop->addEventSource(timer)!=kIOReturnSuccess){timer->release();timer=nullptr;}
        if(timer)setProperty("BookClockVersion",1,32);
        snapshot("SB1ThermalBoot");
        registerService();
        return true;
    }
    void stop(IOService *provider) override {
        if(timer){timer->cancelTimeout();loop->removeEventSource(timer);}
        IOLockLock(guard);
        endLease();
        if (control) {control->release();control=nullptr;}
        IOLockUnlock(guard);
        for (auto &f:fields) removeProperty(f.name);
        IOService::stop(provider);
    }
    void free() override {
        if (control) control->release();
        if(timer)timer->release();
        if(loop)loop->release();
        if (guard) IOLockFree(guard);
        IOService::free();
    }
};
OSDefineMetaClassAndStructors(SB1GTClock, IOService)




