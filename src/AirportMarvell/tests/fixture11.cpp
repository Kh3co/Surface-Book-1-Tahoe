
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#define AIRPORT_WCL 1
#define SB1_COUNT(x) ((void)0)
#define SB1_STATUS(x,y) ((void)0)
#define EXPECT(expr) do{if(!(expr)){printf("failed: %s, line %i\n",#expr,__LINE__);return 1;}}while(0)
enum {IFF_UP=1,IFF_RUNNING=64,IEEE80211_EVT_DRIVER_READY=6, IEEE80211_EVT_DRIVER_STOPPED=7,IEEE80211_CHAN_MAX=255,
IEEE80211_F_BGSCAN=4,IEEE80211_S_SCAN=1,IEEE80211_S_AUTH=2,IEEE80211_S_ASSOC=3,IEEE80211_S_RUN=4};
typedef int IOReturn;
enum {kIOReturnSuccess,kIOReturnBadArgument,kIOReturnBusy,kIOReturnNotReady,kIOReturnUnsupported,kIOReturnError,kIOReturnTimeout};
struct apple80211ScanRequest {uint8_t blob[0x1550];};
int queued,ready,stopped,done,completion;
struct ieee80211com {
 struct {unsigned short if_flags;} ic_if;
 struct {unsigned int ic_flags;} ic_channels[256];
 unsigned int ic_flags,ic_state,ic_des_esslen,ic_wcl_scan_ssid_length;
 bool ic_wcl_scan_requested,ic_wcl_scan_active,ic_wcl_scan_restricted;
 uint8_t ic_wcl_scan_ssid[32],ic_wcl_scan_channels[32];
 int ic_newstate(ieee80211com*,int,int){queued++;return 0;}
 void (*ic_event_handler)(ieee80211com*,int,void*);
};
void evt(ieee80211com*,int n,void*){if(n==6)ready++;if(n==7)stopped++;}
void ieee80211_begin_cache_bgscan(void*){}
struct Marvell8897 {
 struct {ieee80211com ic;bool attached,enabled,radioUp,scanDone,radioDegraded,serviceThread,serviceStop,scanStop;} fSoftc;
 void mwSyncWCLRunning();
 ieee80211com *get80211Controller(){return &fSoftc.ic;}
};
struct Timer{int ms;void setTimeoutMS(int v){ms=v;}void cancelTimeout(){ms=0;}};
struct Controller {int postMessage(void*,int evt,void *s,size_t len,bool){if(evt==237 && len==4){done++;completion=*(int*)s;}return 0;}};
struct AirportMarvellSkywalkInterface {
 Marvell8897 *fHalService;
 Timer *scanSource; Controller *instance;
 bool scanPending,joinPending,scanCompleted,scanSkipCompletion,wclStopping;
 IOReturn beginWCLScan(apple80211ScanRequest *);
 void finishWCLScan(IOReturn);
 void completeWCLScan();
};

namespace AirportWCL {enum {ScanDone=237};
inline uint16_t read16(const uint8_t *p) {
    return uint16_t(p[0]) | uint16_t(p[1]) << 8;
}

inline uint32_t read32(const uint8_t *p) {
    return uint32_t(read16(p)) | uint32_t(read16(p + 2)) << 16;
}

struct ScanRequest {
    uint32_t identifier;
    uint32_t type;
    uint8_t ssid[32];
    uint32_t ssidLength;
    uint8_t bssid[6];
    uint32_t channelCount;
    uint8_t channels[32];
};

inline bool scanChannelSelected(const uint8_t *channels, bool restricted, unsigned channel) {
    return !restricted || (channel < 256 && (channels[channel / 8] & (1U << (channel % 8))));
}

inline bool decodeScan(const void *buffer, size_t length, ScanRequest &out) {
    if (!buffer || length < 0x58)
        return false;
    const uint8_t *p = static_cast<const uint8_t *>(buffer);
    uint32_t count = read32(p + 0x54), ssidLength = read32(p + 0x1c);
    uint32_t type = read32(p + 0x40);
    if (count > 400 || ssidLength > 32 || type < 1 || type > 4 ||
        length < 0x58 + size_t(count) * 12)
        return false;
    out = {};
    out.identifier = read32(p);
    out.type = type;
    out.ssidLength = ssidLength;
    out.channelCount = count;
    memcpy(out.ssid, p + 0x20, ssidLength);
    memcpy(out.bssid, p + 0x14, 6);
    // Native entries are apple80211_channel: version, channel, flags (12 bytes).
    for (uint32_t i = 0; i < count; ++i) {
        const uint8_t *entry = p + 0x58 + size_t(i) * 12;
        uint32_t channel = read32(entry + 4), flags = read32(entry + 8);
        // Do not confuse 6 GHz channel numbers with overlapping 2.4 GHz ones.
        if (!channel || channel > 196 || (flags & 0x2000))
            continue;
        if (((flags & 0x8) && channel > 14) || ((flags & 0x10) && channel <= 14))
            continue;
        out.channels[channel / 8] |= 1U << (channel % 8);
    }
    return true;
}


}
IOReturn AirportMarvellSkywalkInterface::beginWCLScan(apple80211ScanRequest *request)
{
    AirportWCL::ScanRequest scan;
    if (!AirportWCL::decodeScan(request, 0x1550, scan))
        return kIOReturnBadArgument;
    ieee80211com *ic = fHalService->get80211Controller();
    if (!(ic->ic_if.if_flags & IFF_RUNNING))
        return kIOReturnNotReady;
    if (scanPending || joinPending || (ic->ic_flags & IEEE80211_F_BGSCAN))
        return kIOReturnBusy;
    if (ic->ic_state == IEEE80211_S_AUTH || ic->ic_state == IEEE80211_S_ASSOC)
        return kIOReturnBusy;
    if (scan.channelCount) {
        bool usable = false;
        for (unsigned channel = 1; channel <= IEEE80211_CHAN_MAX; ++channel)
            if (ic->ic_channels[channel].ic_flags &&
                AirportWCL::scanChannelSelected(scan.channels, true, channel))
                usable = true;
        if (!usable)
            return kIOReturnUnsupported;
    }
    SB1_COUNT("accepted");
    SB1_STATUS("channelCount", scan.channelCount);
    SB1_STATUS("scanType", scan.type);
    scanPending = true;
    scanCompleted = false;
    // On this FullMAC HAL S_SCAN is also the idle, disconnected state.
    scanSkipCompletion = false;
    ic->ic_wcl_scan_requested = true;
    ic->ic_wcl_scan_active = scan.type != 2;
    ic->ic_wcl_scan_ssid_length = scan.type == 2 ? 0 : scan.ssidLength;
    memcpy(ic->ic_wcl_scan_ssid, scan.ssid, sizeof(scan.ssid));
    ic->ic_wcl_scan_restricted = scan.channelCount != 0;
    memcpy(ic->ic_wcl_scan_channels, scan.channels, sizeof(scan.channels));
    scanSource->setTimeoutMS(20000);
    if (ic->ic_state == IEEE80211_S_RUN) {
        ieee80211_begin_cache_bgscan(&ic->ic_if);
        if (!(ic->ic_flags & IEEE80211_F_BGSCAN)) {
            scanPending = false;
            ic->ic_wcl_scan_requested = false;
            scanSource->cancelTimeout();
            return kIOReturnBusy;
        }
    } else {
        int error = ic->ic_newstate(ic, IEEE80211_S_SCAN, -1);
        if (error) {
            scanPending = false;
            ic->ic_wcl_scan_requested = false;
            scanSource->cancelTimeout();
            return kIOReturnError;
        }
    }
    return kIOReturnSuccess;
}

void AirportMarvellSkywalkInterface::finishWCLScan(IOReturn status)
{
    if (!scanPending)
        return;
    scanPending = false;
    scanCompleted = false;
    scanSource->cancelTimeout();
    fHalService->get80211Controller()->ic_wcl_scan_requested = false;
    SB1_COUNT("completed");
    SB1_STATUS("completion", status);
    IOReturn sent = instance->postMessage(this, AirportWCL::ScanDone, &status, sizeof(status), true);
    SB1_STATUS("donePostStatus", sent);
}

void AirportMarvellSkywalkInterface::completeWCLScan()
{
    if (!wclStopping)
        finishWCLScan(scanCompleted ? kIOReturnSuccess : kIOReturnTimeout);
}

void Marvell8897::mwSyncWCLRunning()
{
#ifdef AIRPORT_WCL
    auto *ic = &fSoftc.ic;
    auto *flags = &ic->ic_if.if_flags;
    unsigned short before = __atomic_load_n(flags, __ATOMIC_ACQUIRE);
    for (;;) {
        const bool ready = (before & IFF_UP) && fSoftc.enabled && fSoftc.attached &&
            fSoftc.radioUp && fSoftc.scanDone && !fSoftc.radioDegraded &&
            fSoftc.serviceThread && !fSoftc.serviceStop && !fSoftc.scanStop;
        const unsigned short after = ready ? before | IFF_RUNNING : before & ~IFF_RUNNING;
        if (before == after) break;
        if (!__atomic_compare_exchange_n(flags, &before, after, false,
                                         __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) continue;
        if (ic->ic_event_handler && !fSoftc.scanStop)
            ic->ic_event_handler(ic, ready ? IEEE80211_EVT_DRIVER_READY :
                                            IEEE80211_EVT_DRIVER_STOPPED, nullptr);
        break;
    }
#endif
}


int main(){
 Marvell8897 hal={}; Timer timer={}; Controller ctl={};
 AirportMarvellSkywalkInterface x={&hal,&timer,&ctl};
 auto &sc=hal.fSoftc;auto &ic=sc.ic;
 ic.ic_state=IEEE80211_S_SCAN;ic.ic_event_handler=evt;
 ic.ic_if.if_flags=IFF_UP;sc.enabled=sc.attached=true;
 apple80211ScanRequest req={};req.blob[0x40]=1;
 EXPECT(x.beginWCLScan(&req)==kIOReturnNotReady);
 sc.radioUp=sc.scanDone=sc.serviceThread=true;
#if OLD
 ic.ic_if.if_flags|=IFF_RUNNING;
 EXPECT(x.beginWCLScan(&req)==0 && !queued && x.scanPending);
 puts("Test10: not ready, and no rescan even with RUNNING forced");return 0;
#else
 hal.mwSyncWCLRunning();hal.mwSyncWCLRunning();
 EXPECT(ready==1 && (ic.ic_if.if_flags&IFF_RUNNING));
 EXPECT(!x.beginWCLScan(&req) && queued==1 && timer.ms==20000);
 EXPECT(x.beginWCLScan(&req)==kIOReturnBusy);
 x.scanCompleted=true;x.completeWCLScan();
 EXPECT(done==1 && !x.scanPending && !ic.ic_wcl_scan_requested && !completion);
 req.blob[0x54]=1;req.blob[0x5c]=36;
 EXPECT(x.beginWCLScan(&req)==kIOReturnUnsupported);
 ic.ic_channels[36].ic_flags=1;req.blob[0x1c]=3;
 EXPECT(!x.beginWCLScan(&req) && queued==2 && !x.scanSkipCompletion);
 x.completeWCLScan();EXPECT(done==2 && completion==kIOReturnTimeout);
 req.blob[0x1c]=33;
 EXPECT(x.beginWCLScan(&req)==kIOReturnBadArgument && queued==2);
 sc.enabled=false;hal.mwSyncWCLRunning();
 EXPECT(stopped==1 && !(ic.ic_if.if_flags&IFF_RUNNING));
 sc.enabled=true;hal.mwSyncWCLRunning();EXPECT(ready==2);
 puts("Test11: PASS ready, rescan, busy, completion, channel filter, timeout, invalid data, off/on");return 0;
#endif
}
