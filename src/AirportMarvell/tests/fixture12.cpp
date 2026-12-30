
// Test12, GPL-2.0-only. Standalone: c++ -std=c++14 fixture12.cpp -o fixture
// Extracted real worker code, simulated firmware/IOKit. No radio or credentials.
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#define EXPECT(x) do {if(!(x)){printf("Failed: %s at %d\n",#x,__LINE__);abort();}}while(0)
using UInt8=uint8_t; using UInt16=uint16_t; using UInt32=uint32_t; using UInt64=uint64_t;
using IOReturn=int;
enum {kIOReturnSuccess=0,kIOReturnBusy,kIOReturnNotReady,kIOReturnBadArgument,MW_GATE_MAC,
      IEEE80211_EVT_MW_MAC_APPLIED=9, IEEE80211_EVT_MW_MAC_FAILED=10,
      IFF_RUNNING=64,IEEE80211_S_AUTH=2,HOSTCMD_MAC_ADDRESS=0x4d};
struct MwMacAddrCmd {UInt16 action; UInt8 mac[6];};
struct MwCmdReply {UInt8 bytes[8]; const UInt8 *data(){return bytes;}};
struct IC {
    bool ic_wcl_mac_reconfig,ic_wcl_join_requested;
    int ic_state;
    struct{int if_flags;} ic_if;
    void (*ic_event_handler)(IC*,int,void*);
};
struct Softc {
    IC ic;
    bool macValid,radioUp,radioDegraded,serviceThread,serviceStop,serviceExited,resumeReinit,restartPending,
         assocAid,joinPending,assocPending,chipGate,refreshPending,extScanRunning,bgScanActive;
    struct {bool scan;} sta;
    UInt32 macJob;
    UInt8 mac[6],macRequested[6],macFactory[6];
    UInt64 macQueuedMs;
    UInt32 macQueued,macCoalesced,macConfirmed,macFailure,macRollback,macFwResult,macLastMs;
};
static UInt64 now;
static int event,count;
static bool rejectGate;
static UInt64 mwAbsMs(){return now;}
static UInt32 mwChipTake(Softc *s,UInt32 owner,UInt32 wait,const char *){
    EXPECT(!wait && !s->chipGate && owner==MW_GATE_MAC);
    if(rejectGate)return 0;
    s->chipGate=true;return 123;
}
static void mwChipPut(Softc *s,UInt32 token){EXPECT(s->chipGate && token==123);s->chipGate=false;}
static UInt8 factory[6]={0,1,2,3,4,5},priv[6]={2,2,3,4,5,6};
struct Marvell8897 {
    Softc fSoftc;
    UInt8 device[6],host[6];int commands,fail,signals;bool busy;
    bool mwCommandBusy(){return busy;}
    void mwSignalWork(){++signals;}
    bool mwPublishMac(bool boot){
        EXPECT(!boot && !fSoftc.chipGate);
        memcpy(host,fSoftc.mac,6);
        return fail!=7 || !memcmp(host,factory,6);
    }
    bool hwSendCommand(UInt16 id,UInt16 action,UInt16 len,MwMacAddrCmd *cmd,UInt32 timeout,
                       MwCmdReply &rep,UInt16 *size, UInt16 *result){
        EXPECT(id==0x4d && cmd->action==action && len==8 && timeout==500 && fSoftc.chipGate);
        ++commands;*size=8;*result=0;
        if(action==1) {
            if((fail==3 && commands==1)||fail==8){*result=2;return true;}
            memcpy(device,cmd->mac,6);
        } else {
            UInt8 zeros[6]={}; EXPECT(action==0 && !memcmp(zeros,cmd->mac,6));
            memcpy(rep.bytes+2,device,6);
            if(commands==2){
                if(fail==4){*result=65535;return false;}
                if(fail==5)*size=7;
                if(fail==6)rep.bytes[2]^=1;
            }
        }
        return true;
    }
    IOReturn mwQueueMac(const UInt8*);
    UInt32 mwProgramMac(const UInt8*);
    bool mwProcessMac();
    void init(){
        memset(this,0,sizeof(*this));event=count=0;now=400;rejectGate=false;
        auto &s=fSoftc; s.ic.ic_state=1;s.ic.ic_if.if_flags=IFF_RUNNING;
        s.macValid=s.radioUp=s.serviceThread=true;
        s.ic.ic_event_handler=[](IC *ic,int code,void*) {
            EXPECT(ic->ic_wcl_mac_reconfig);
            ic->ic_wcl_mac_reconfig=false;event=code;++count;
        };
        memcpy(s.macFactory,factory,6);memcpy(s.mac,factory,6);memcpy(host,factory,6);memcpy(device,factory,6);
    }
    void consistent(UInt8 *expected){
        EXPECT(!memcmp(host,expected,6) && !memcmp(device,expected,6) && !memcmp(fSoftc.mac,expected,6));
        EXPECT(!memcmp(fSoftc.macFactory,factory,6) && !fSoftc.macJob && !fSoftc.chipGate);
    }
};
// Service-thread station address update (WCL private address or factory restore).
// Never wait on the chip while WCL holds its gate. Scans call back into WCL.
IOReturn
Marvell8897::mwQueueMac(const UInt8 *addr)
{
    auto &sc = fSoftc;
    auto &ic = sc.ic;
    if (!addr || (!((addr[0] & 3) == 2) && memcmp(addr, sc.macFactory, 6)))
        return kIOReturnBadArgument;
    const UInt32 state = __atomic_load_n(&sc.macJob, __ATOMIC_ACQUIRE);
    if (state == 2 && !memcmp(sc.macRequested, addr, 6)) {
        ++sc.macCoalesced;
        return kIOReturnSuccess;
    }
    if (state || ic.ic_wcl_mac_reconfig || sc.assocAid || sc.joinPending ||
        sc.assocPending || ic.ic_wcl_join_requested || ic.ic_state >= IEEE80211_S_AUTH)
        return kIOReturnBusy;
    if (!sc.macValid || !sc.radioUp || sc.radioDegraded || !sc.serviceThread ||
        sc.serviceStop || sc.serviceExited || sc.resumeReinit || sc.restartPending ||
        !ic.ic_event_handler || !(ic.ic_if.if_flags & IFF_RUNNING))
        return kIOReturnNotReady;
    UInt32 idle = 0;
    if (!__atomic_compare_exchange_n(&sc.macJob, &idle, 1u, false,
                                      __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE))
        return kIOReturnBusy;
    memcpy(sc.macRequested, addr, 6);
    sc.macQueuedMs = mwAbsMs();
    ++sc.macQueued;
    ic.ic_wcl_mac_reconfig = true;
    __atomic_store_n(&sc.macJob, 2u, __ATOMIC_RELEASE);
    mwSignalWork();
    return kIOReturnSuccess; // accepted; joining is gated by the confirmed result
}

UInt32
Marvell8897::mwProgramMac(const UInt8 *address)
{
    // mwifiex HostCmd_CMD_802_11_MAC_ADDRESS. Body starts with LE16 action.
    MwMacAddrCmd cmd = {};
    static_assert(sizeof(cmd) == 8, "bad MAC_ADDRESS wire size");
    MwCmdReply reply;
    UInt16 length = 0, result = 0xffff;
    cmd.action = 1;
    memcpy(cmd.mac, address, 6);
    bool ok = hwSendCommand(HOSTCMD_MAC_ADDRESS, 1, sizeof(cmd), &cmd,
                            500, reply, &length, &result);
    fSoftc.macFwResult = result;
    if (!ok || result) return 3;
    cmd.action = 0;
    memset(cmd.mac, 0, 6);
    ok = hwSendCommand(HOSTCMD_MAC_ADDRESS, 0, sizeof(cmd), &cmd,
                       500, reply, &length, &result);
    fSoftc.macFwResult = result;
    if (!ok || result) return 4;
    if (!reply.data() || length < sizeof(cmd)) return 5;
    if (memcmp(reply.data() + 2, address, 6)) return 6;
    return 0;
}

bool
Marvell8897::mwProcessMac()
{
    auto &sc = fSoftc;
    const UInt32 state = __atomic_load_n(&sc.macJob, __ATOMIC_ACQUIRE);
    if (state != 2) return state != 0;
    auto &ic = sc.ic;
    UInt32 failure = 0;
    if (mwAbsMs() - sc.macQueuedMs > 12000) failure = 1;
    else if (!(ic.ic_if.if_flags & IFF_RUNNING) || sc.assocAid || sc.joinPending ||
             sc.assocPending || ic.ic_wcl_join_requested || ic.ic_state >= IEEE80211_S_AUTH)
        failure = 2;
    else if (sc.chipGate || sc.refreshPending || sc.sta.scan || sc.extScanRunning ||
             sc.bgScanActive || mwCommandBusy()) return true;
    sc.macRollback = 0;
    sc.macFwResult = 0;
    if (!failure) {
        UInt32 token = mwChipTake(&sc, MW_GATE_MAC, 0, "private-address");
        if (!token) return true;
        UInt8 previous[6];
        memcpy(previous, sc.mac, sizeof(previous));
        failure = mwProgramMac(sc.macRequested);
        if (!failure) memcpy(sc.mac, sc.macRequested, 6);
        mwChipPut(&sc, token);
        // Publication calls the host networking stack; never hold a chip token.
        if (!failure && !mwPublishMac(false)) failure = 7;
        if (failure) {
            const UInt32 result = sc.macFwResult;
            memcpy(sc.mac, previous, 6);
            const UInt32 restore = mwChipTake(&sc, MW_GATE_MAC, 0, "address-restore");
            bool restored = false;
            if (restore) {
                restored = mwProgramMac(previous) == 0;
                mwChipPut(&sc, restore);
            }
            if (failure == 7 && !mwPublishMac(false)) restored = false;
            sc.macRollback = restored ? 1 : 2;
            sc.macFwResult = result;
        } else {
            ++sc.macConfirmed;
        }
    }
    sc.macFailure = failure;
    sc.macLastMs = (UInt32)(mwAbsMs() - sc.macQueuedMs);
    __atomic_store_n(&sc.macJob, 0u, __ATOMIC_RELEASE);
    if (ic.ic_event_handler)
        ic.ic_event_handler(&ic, failure ? IEEE80211_EVT_MW_MAC_FAILED :
                                          IEEE80211_EVT_MW_MAC_APPLIED, nullptr);
    return true;
}

int main(){
    Marvell8897 m;m.init();auto &s=m.fSoftc;
    UInt8 other[6]={4,1,2,3,4,5},multicast[6]={3,1,2,3,4,5};
    EXPECT(m.mwQueueMac(other)==kIOReturnBadArgument && m.mwQueueMac(multicast)==kIOReturnBadArgument);
    s.serviceStop=true;EXPECT(m.mwQueueMac(priv)==kIOReturnNotReady);s.serviceStop=false;
    s.assocAid=true;EXPECT(m.mwQueueMac(priv)==kIOReturnBusy);s.assocAid=false;
    EXPECT(!m.mwProcessMac() && !m.commands && !count);
    UInt8 requested[6];memcpy(requested,priv,6);
    EXPECT(!m.mwQueueMac(requested));memset(requested,0,6);
    EXPECT(!m.mwQueueMac(priv) && s.macCoalesced==1 && m.signals==1);
    EXPECT(m.mwQueueMac(factory)==kIOReturnBusy);
    s.refreshPending=true;EXPECT(m.mwProcessMac());now+=3000;s.refreshPending=false;
    rejectGate=true;EXPECT(m.mwProcessMac());rejectGate=false;
    m.busy=true;EXPECT(m.mwProcessMac());m.busy=false;
    EXPECT(!m.commands && !count && s.macJob==2 && s.ic.ic_wcl_mac_reconfig);
    EXPECT(m.mwProcessMac() && !m.mwProcessMac() && m.commands==2 && count==1 && event==9);
    EXPECT(s.macConfirmed==1 && s.macLastMs==3000);m.consistent(priv);
    EXPECT(!m.mwQueueMac(factory) && m.mwProcessMac() && event==9 && count==2 && m.commands==4);
    m.consistent(factory);
    puts("PASS address validation, no live switch, copied input, coalescing, scan delay, gate contention, SET+GET, factory restore");
    for(int f=1;f<=8;++f) {
        m.init();m.fail=f;EXPECT(!m.mwQueueMac(priv));
        if(f==1)now+=12001;
        if(f==2)s.assocPending=true;
        EXPECT(m.mwProcessMac() && !m.mwProcessMac() && count==1 && event==10 && !s.macConfirmed);
        EXPECT(s.macFailure==(f==8?3:f) && s.macRollback==(f<3?0:(f==8?2:1)));
        EXPECT(!s.ic.ic_wcl_mac_reconfig);
        m.consistent(factory);
        m.fail=0;s.assocPending=false;
        EXPECT(!m.mwQueueMac(priv) && m.mwProcessMac() && count==2 && event==9);
        m.consistent(priv);
    }
    puts("PASS deadline, state conflict, firmware errors, short/mismatched readback, BSD error, rollback failure, retries");
}
