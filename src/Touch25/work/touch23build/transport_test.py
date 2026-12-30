"""Offline host-side tests for the actual report methods. No hardware access."""
from pathlib import Path
import os, subprocess, tempfile

root = Path(__file__).resolve().parent
zig = Path(os.environ.get('ZIG', root.parent / 'occheck/zig/ziglang/zig.exe'))
source = (root / 'Big/Dependencies/BigSurfaceHIDDriver/BigSurfaceHIDDriver/VoodooI2CHIDDevice.cpp').read_text()
methods = ''
for method in ['setReport', 'getReport']:
    i = source.index('IOReturn VoodooI2CHIDDevice::' + method + '(')
    methods += source[i:source.index('\n}', i)+2] + '\n'
stub = r"""
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
typedef uint8_t UInt8;
typedef uint16_t UInt16;
typedef uint32_t IOOptionBits;
typedef int IOReturn;
typedef unsigned IOHIDReportType;
enum { kIOReturnSuccess=0, kIOReturnBadArgument=1, kIOReturnIOError=2, kIOReturnNoMemory=3 };
enum { kIOHIDReportTypeInput=0, kIOHIDReportTypeOutput=1, kIOHIDReportTypeFeature=2 };
static bool deny;
static size_t allocSize;
static void *IOMalloc(size_t n) { if (deny) return NULL; assert(!allocSize); allocSize=n; return malloc(n); }
static void IOFree(void *p, size_t n) { assert(n==allocSize); free(p); allocSize=0; }
static void IOSleep(unsigned) {}
struct IOMemoryDescriptor {
    UInt8 bytes[512];
    unsigned length;
    unsigned getLength() { return length; }
    unsigned readBytes(unsigned off, void *p, unsigned n) {
        assert(off+n<=length && length<=sizeof(bytes)); memcpy(p,bytes+off,n); return n;
    }
    unsigned writeBytes(unsigned off, const void *p, unsigned n) {
        assert(off+n<=length && length<=sizeof(bytes)); memcpy(bytes+off,p,n); return n;
    }
};
struct FakeBus {
    UInt8 last[600], reply[600];
    unsigned len, rxlen, writes;
    int error;
    IOReturn writeI2C(UInt8 *p, UInt16 n) {
        assert(n<=sizeof(last) && n==allocSize); memcpy(last,p,n); len=n; ++writes; return error;
    }
    IOReturn writeReadI2C(UInt8 *p, UInt16 n, UInt8 *r, UInt16 rc) {
        assert(n<=sizeof(last) && rc==allocSize && rc<=sizeof(reply));
        memcpy(last,p,n); len=n; memcpy(r,reply,rc); rxlen=rc; return error;
    }
};
struct VoodooI2CHIDDevice {
    struct { UInt16 wCommandRegister, wDataRegister, wVendorID, wProductID; } hid_descriptor;
    FakeBus *api;
    UInt8 trace[14];
    unsigned updates;
    void setProperty(const char *name, const void *p, unsigned n) {
        assert(!strcmp(name,"SB1DTXLastRead") && n==sizeof(trace)); memcpy(trace,p,n); ++updates;
    }
    IOReturn setReport(IOMemoryDescriptor*, IOHIDReportType, IOOptionBits);
    IOReturn getReport(IOMemoryDescriptor*, IOHIDReportType, IOOptionBits);
};
"""
checks = r"""
int main() {
    FakeBus bus={};
    VoodooI2CHIDDevice dev={{5,6,0x045e,0x0914},&bus};
    IOMemoryDescriptor user={{0x24,5},17};
    // DSDT SAM.SCMD fixture. Synthetic only, never sent to a real device.
    const UInt8 gold[26]={5,0,0x3f,3,0x24,6,0,19,0,0x24,5};
    assert(!dev.setReport(&user,2,0x24));
    assert(bus.len==26 && !memcmp(bus.last,gold,26));
    puts("PASS: 17-byte Feature 24 matches the 26-byte DSDT template");
    const UInt8 get[7]={5,0,0x3f,2,0x24,6,0};
    memcpy(bus.reply,gold+7,19);
    IOMemoryDescriptor out={{},17};
    assert(!dev.getReport(&out,2,0x24));
    assert(bus.len==7 && bus.rxlen==19 && !memcmp(bus.last,get,7));
    assert(!memcmp(out.bytes,user.bytes,17));
    assert(dev.updates==1 && dev.trace[0]==17 && !memcmp(dev.trace+6,bus.reply,8));
    out.length=61;
    memset(bus.reply+19,0xad,44);
    assert(!dev.getReport(&out,2,0x24));
    for(unsigned i=17;i<61;++i) assert(out.bytes[i]==0);
    assert(!memcmp(out.bytes,user.bytes,17));
    puts("PASS: GetReport 17/61, command, trace, ID and cleared padding");
    memset(out.bytes,0x52,61);
    bus.reply[0]=0;
    assert(dev.getReport(&out,2,0x24)==kIOReturnIOError);
    bus.reply[0]=64;
    assert(dev.getReport(&out,2,0x24)==kIOReturnIOError);
    bus.reply[0]=19; bus.reply[2]=0x25;
    assert(dev.getReport(&out,2,0x24)==kIOReturnIOError);
    bus.reply[2]=0x24;
    bus.error=819;
    assert(dev.getReport(&out,2,0x24)==819 && dev.trace[2]==(819&255));
    assert(dev.setReport(&user,2,0x24)==819);
    for(unsigned i=0;i<61;++i) assert(out.bytes[i]==0x52);
    bus.error=0;
    unsigned logs=dev.updates;
    dev.hid_descriptor.wProductID=1;
    assert(!dev.getReport(&out,2,0x24) && dev.updates==logs);
    dev.hid_descriptor.wProductID=0x0914;
    assert(!dev.getReport(&out,0,0x24) && dev.updates==logs);
    puts("PASS: failed, empty, mismatched, oversized and non-SAM replies");
    for(unsigned id=1; id<=255; ++id) {
        for(unsigned type=1; type<=2; ++type) {
            user.length=17;
            user.bytes[0]=id;
            for(unsigned i=1;i<17;++i) user.bytes[i]=i*11;
            assert(!dev.setReport(&user,type,id));
            const bool ext=id>=15;
            assert(bus.len==25+ext && bus.last[2]==((type+1)*16+(ext?15:id)) && bus.last[3]==3);
            if(ext) assert(bus.last[4]==id);
            assert(bus.last[4+ext]==6 && bus.last[6+ext]==19);
            assert(!memcmp(bus.last+8+ext,user.bytes,17));
            memcpy(bus.reply,bus.last+6+ext,19);
            out.length=17;
            assert(!dev.getReport(&out,type==2 ? 2 : 0,id));
            assert(!memcmp(out.bytes,user.bytes,17));
            assert(bus.len==6+ext && bus.last[3]==2);
            if(ext) assert(bus.last[4]==id);
        }
    }
    puts("PASS: numbered report IDs 01..FF, output, input and feature");
    user.length=17; user.bytes[0]=0;
    assert(!dev.setReport(&user,1,0) && bus.len==24 && bus.last[6]==18);
    user.bytes[0]=0x04;
    assert(!dev.setReport(&user,1,0x24) && bus.len==27 && bus.last[9]==0x24 && bus.last[10]==4);
    user.length=350; user.bytes[0]=0x24;
    assert(!dev.setReport(&user,2,0x24) && bus.len==359 && bus.last[7]==96 && bus.last[8]==1);
    deny=true;
    assert(dev.setReport(&user,1,0x24)==kIOReturnNoMemory);
    assert(dev.getReport(&user,2,0x24)==kIOReturnNoMemory);
    deny=false;
    user.length=0;
    assert(dev.setReport(&user,1,0x24)==kIOReturnBadArgument);
    assert(dev.getReport(&user,2,0x24)==kIOReturnBadArgument);
    user.length=65535;
    assert(dev.setReport(&user,1,0x24)==kIOReturnBadArgument);
    assert(dev.getReport(&user,2,0x24)==kIOReturnBadArgument);
    assert(!allocSize);
    puts("PASS: original no-ID convention, payload-only, large frames and invalid lengths");
}
"""
with tempfile.TemporaryDirectory(dir=root) as temp:
    src = Path(temp) / 'frame.cpp'
    exe = Path(temp) / 'frame.exe'
    src.write_text(stub + methods + checks)
    env = dict(os.environ, ZIG_LOCAL_CACHE_DIR=str(root/'cache/local'), ZIG_GLOBAL_CACHE_DIR=str(root/'cache/global'))
    subprocess.run([zig, 'cc', '-std=c++14','-O1', '-x', 'c++', src, '-o', exe], check=True, cwd=temp, env=env)
    subprocess.run([exe], check=True, cwd=temp)
