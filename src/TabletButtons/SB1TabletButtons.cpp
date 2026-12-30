// Surface Book 1, SSDT-Surface-Book_Patches, macOS 26.1 x86_64.
// Translate only power and volume. No writes to the embedded controller.
#include <IOKit/IOBufferMemoryDescriptor.h>
#include <IOKit/hid/IOHIDDevice.h>
#include <IOKit/acpi/IOACPITypes.h>
#include <IOKit/IOMessage.h>

// Consumer Control, Volume Increment and Volume Decrement plus Power, one input byte.
static const UInt8 descriptor[] = {
    0x05,0x0c, 0x09,0x01, 0xa1,0x01,
    0x15,0x00, 0x25,0x01, 0x75,0x01, 0x95,0x03,
    0x09,0xe9, 0x09,0xea, 0x09,0x30, 0x81,0x02,
    0x75,0x05, 0x95,0x01, 0x81,0x03, 0xc0
};

class SB1TabletButtons final : public IOHIDDevice {
    OSDeclareDefaultStructors(SB1TabletButtons)
    UInt32 counts[6];
    UInt8 held;
    bool started;
public:
    bool handleStart(IOService *p) override {
        if (!IOHIDDevice::handleStart(p)) return false;
        held = 0;
        for (unsigned i = 0; i < 6; ++i) counts[i] = 0;
        setProperty("Built-In", kOSBooleanTrue);
        setProperty("HIDDefaultBehavior", kOSBooleanTrue);
        setProperty("SB1VolumeBuild", "Test21");
        setProperty("SB1Held", static_cast<UInt64>(0), 8);
        started = true;
        return true;
    }
    void handleStop(IOService *p) override {
        started = false;
        IOHIDDevice::handleStop(p);
    }
    IOReturn newReportDescriptor(IOMemoryDescriptor **out) const override {
        *out=IOBufferMemoryDescriptor::withBytes(descriptor,sizeof(descriptor),kIODirectionNone);
        return *out ? kIOReturnSuccess : kIOReturnNoMemory;
    }
    OSString *newTransportString() const override { return OSString::withCString("ACPI"); }
    OSString *newProductString() const override { return OSString::withCString("Surface Book Buttons"); }
    OSString *newManufacturerString() const override { return OSString::withCString("Microsoft"); }
    OSNumber *newVendorIDNumber() const override { return OSNumber::withNumber(0x045e,32); }
    OSNumber *newProductIDNumber() const override { return OSNumber::withNumber(0x5342,32); }
    OSNumber *newPrimaryUsagePageNumber() const override { return OSNumber::withNumber(12,32); }
    OSNumber *newPrimaryUsageNumber() const override { return OSNumber::withNumber(1,32); }
    IOReturn message(UInt32 type, IOService *sender, void *arg) override;
};
OSDefineMetaClassAndStructors(SB1TabletButtons,IOHIDDevice)

IOReturn SB1TabletButtons::message(UInt32 type, IOService *sender, void *arg) {
    if (type != kIOACPIMessageDeviceNotification || !arg)
        return IOHIDDevice::message(type,sender,arg);
    if (!started || isInactive()) return kIOReturnNotReady;
    const UInt32 event = *static_cast<const UInt32 *>(arg);
    UInt8 next = held;
    unsigned index;
    switch(event) {
        case 0x1148: next |= 1; index=0; break;
        case 0x1248: next &= ~1; index=1; break;
        case 0x1149: next |= 2; index=2; break;
        case 0x1249: next &= ~2; index=3; break;
        case 0x117f: next |= 4; index=4; break;
        case 0x127f: next &= ~4; index=5; break;
        default: return kIOReturnSuccess;
    }
    static const char * const keys[]={"SB1UpPress","SB1UpRelease","SB1DownPress","SB1DownRelease","SB1PowerPress","SB1PowerRelease"};
    setProperty(keys[index],++counts[index],32);
    if (held==next) return kIOReturnSuccess;
    auto report=IOBufferMemoryDescriptor::withBytes(&next,sizeof(next),kIODirectionNone);
    if (!report) return kIOReturnNoMemory;
    const IOReturn ret=handleReport(report,kIOHIDReportTypeInput,kIOHIDOptionsTypeNone);
    report->release();
    if (ret==kIOReturnSuccess) held=next;
    setProperty("SB1Held",held,8);
    setProperty("SB1ReportResult",static_cast<UInt32>(ret),32);
    return ret;
}
