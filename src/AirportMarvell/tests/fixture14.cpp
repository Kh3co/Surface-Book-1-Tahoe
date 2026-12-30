
#include "WCL.hpp"
#include <stdio.h>
#include <errno.h>
#define AIRPORT_WCL 1
#define SB1_COUNT(x) ((void)0)
#define SB1_STATUS(x,y) ((void)(y))
#define EXPECT(expr) do{if(!(expr)){printf("failed: %s, line %i\n",#expr,__LINE__);return 1;}}while(0)
#define bzero(p,n) memset((p),0,(n))
#define explicit_bzero(p,n) memset((p),0,(n))
#define OSDynamicCast(T,p) static_cast<T *>(p)
using OSObject=void;
using IOReturn=int;
enum {IFF_UP=1,IFF_RUNNING=64,IEEE80211_EVT_DRIVER_READY=6, IEEE80211_EVT_DRIVER_STOPPED=7,IEEE80211_CHAN_MAX=255,
 IEEE80211_EVT_WCL_SCAN_FAILED=11,IEEE80211_EVT_SCAN_DONE=4,IEEE80211_EVT_DRIVER_RESET_BEGIN=8,IEEE80211_EVT_COUNTRY_CODE_UPDATE=3,
 IEEE80211_EVT_MW_MAC_APPLIED=9,IEEE80211_EVT_MW_MAC_FAILED=10,
 IEEE80211_F_BGSCAN=4,IEEE80211_F_DESBSSID=8,IEEE80211_F_AUTO_JOIN=16,IEEE80211_F_PSK=32,
 IEEE80211_S_SCAN=1,IEEE80211_S_AUTH=2,IEEE80211_S_ASSOC=3,IEEE80211_S_RUN=4,
 IEEE80211_REASON_AUTH_LEAVE=3,IEEE80211_AKM_8021X=1,IEEE80211_AKM_SHA256_8021X=2,
 IEEE80211_NWKEY_WEP=1,IEEE80211_PMK_LEN=32,IEEE80211_ELEMID_RSN=48,
 IEEE80211_WPA_AKM_8021X=1,IEEE80211_WPA_AKM_PSK=2,IEEE80211_WPA_AKM_SHA256_8021X=4,IEEE80211_WPA_AKM_SHA256_PSK=8,
 IEEE80211_WPA_CIPHER_CCMP=1,IEEE80211_WPA_CIPHER_TKIP=2,IEEE80211_WPA_PROTO_WPA1=1,IEEE80211_WPA_PROTO_WPA2=2,
 APPLE80211_AUTHTYPE_WPA=1,APPLE80211_AUTHTYPE_WPA_PSK=2,APPLE80211_AUTHTYPE_WPA2=4,APPLE80211_AUTHTYPE_WPA2_PSK=8,
 APPLE80211_AUTHTYPE_SHA256_8021X=2048,APPLE80211_AUTHTYPE_SHA256_PSK=1024};
enum {kIOReturnSuccess,kIOReturnBadArgument,kIOReturnBusy,kIOReturnNotReady,kIOReturnUnsupported,kIOReturnError,
 kIOReturnTimeout,kIOReturnOffline,kIOReturnAborted,kIOReturnNoMemory};
struct apple80211ScanRequest {uint8_t blob[0x1550];};
struct apple80211AssocCandidates {uint8_t blob[0x2cc];};
struct ieee80211_wpaparams {unsigned i_enabled,i_protos,i_akms,i_ciphers,i_groupcipher;};
struct ieee80211_nwkey {unsigned i_wepon,i_defkid;struct {unsigned i_keylen;uint8_t *i_keydat;} i_key[4];};
int queued,ready,stopped,done,completion,joins,scanAtJoin,joinDone,joinStatus,driverAvailable,aborted,nextError;
static uint64_t now=20000;
static uint64_t sb1ScanMs(){return now;}
int hints,results,byteSeen;
struct TestBss {int ni_port_valid;};
struct ieee80211com {
 TestBss *ic_bss;
 struct {unsigned short if_flags;} ic_if;
 struct {unsigned int ic_flags;} ic_channels[256];
 unsigned int ic_flags,ic_state,ic_des_esslen,ic_wcl_scan_ssid_length,ic_deauth_reason;
 bool ic_wcl_scan_requested,ic_wcl_scan_active,ic_wcl_scan_restricted;
 bool ic_wcl_mac_reconfig,ic_wcl_mac_failed,ic_wcl_join_requested,ic_wcl_enterprise;
 uint8_t ic_wcl_scan_ssid[32],ic_wcl_scan_channels[32],ic_psk[32],ic_des_essid[32],ic_des_bssid[6];
 int ic_newstate(ieee80211com*,int,int){
   if(ic_wcl_join_requested){joins++;scanAtJoin=done;}else queued++;
   int error=nextError;nextError=0;return error;
 }
 void (*ic_event_handler)(ieee80211com*,int,void*);
};
void ieee80211_begin_cache_bgscan(void*){}
void ieee80211_disable_rsn(ieee80211com*){}
void ieee80211_disable_wep(ieee80211com*){}
void ieee80211_new_state(ieee80211com*,int,int){}
int ieee80211_ioctl_setwpaparms(ieee80211com*,ieee80211_wpaparams*){return 0;}
int ieee80211_ioctl_setnwkeys(ieee80211com*,ieee80211_nwkey*){return 0;}
void *ieee80211_pmksa_add(ieee80211com *ic,int,void*,void*,int){return ic;}
struct Marvell8897 {
 struct {ieee80211com ic;bool attached,enabled,radioUp,scanDone,radioDegraded,serviceThread,serviceStop,scanStop;} fSoftc;
 void mwRequestIdleRefresh(){++hints;} void mwRequestEnterprise(bool){} void mwCancelAssociation(){}
 void mwSyncWCLRunning();
 ieee80211com *get80211Controller(){return &fSoftc.ic;}
};
struct Timer{int ms;void setTimeoutMS(int v){ms=v;}void cancelTimeout(){ms=-1;}};
using IOTimerEventSource=Timer;
struct Controller {
 Marvell8897 *marvell(){static Marvell8897 hal;return &hal;}
 int postMessage(void*,int evt,void *s,size_t len,bool){
   if(evt==AirportWCL::ScanResult && len>sizeof(AirportWCL::BeaconMetadata)) {
      results++;byteSeen=((uint8_t*)s)[sizeof(AirportWCL::BeaconMetadata)];
   }
   if(evt==AirportWCL::ScanDone && len==4){done++;completion=*(int*)s;}
   if(evt==AirportWCL::ConnectComplete && len==sizeof(AirportWCL::ConnectionEvent)){
     joinDone++;joinStatus=static_cast<AirportWCL::ConnectionEvent*>(s)->peers[0].driverStatus;
   }
   if(evt==AirportWCL::DriverAvailable)driverAvailable++;
   if(evt==AirportWCL::JoinAbortComplete)aborted++;
   return 0;
 }
};
struct AirportMarvellSkywalkInterface {
 Marvell8897 *fHalService;
 Timer *scanSource; Controller *instance; Timer *joinTimer;
 bool scanPending,joinPending,scanCompleted,scanSkipCompletion,wclStopping,joinDeferred;
#if VER == 14
 AirportWCL::RecentNetworks *recentNetworks;bool cacheReply;
#endif
 bool wclBssValid,assocNotified,firstBeaconNotified,portAuthorized,disassocIsVoluntary;
 unsigned current_authtype_lower,current_authtype_upper,wclAssociatedBeacons;
 uint8_t joinBSSID[6],wclBeaconInfo[32];
 AirportWCL::JoinRequest deferredJoin;
 IOReturn beginWCLScan(apple80211ScanRequest *);
 void finishWCLScan(IOReturn);
 void completeWCLScan();
 IOReturn beginWCLJoin(apple80211AssocCandidates*);
 IOReturn startWCLJoin(AirportWCL::JoinRequest &);
 void resumeWCLJoin();
 void finishWCLJoin(uint16_t,uint16_t,IOReturn);
 static void wclJoinTimeout(OSObject *,IOTimerEventSource *);
 IOReturn leaveWCLNetwork();
 IOReturn abortWCLJoin();
 void updateWCLLinkQuality(bool){}
 void clearWCLPMKSA(){}
 void deferWCLCountryUpdate(){}
 void handleWCLEvent(int,void*);
};
AirportMarvellSkywalkInterface *sink;
void evt(ieee80211com*,int n,void *data){
 if(n==IEEE80211_EVT_DRIVER_READY)ready++;
 if(n==IEEE80211_EVT_DRIVER_STOPPED)stopped++;
 sink->handleWCLEvent(n,data);
}
bool zero(const void *p,size_t n){
 auto v=static_cast<const uint8_t*>(p);while(n--)if(*v++)return false;return true;
}

IOReturn AirportMarvellSkywalkInterface::beginWCLScan(apple80211ScanRequest *request)
{
    AirportWCL::ScanRequest scan;
    if (!AirportWCL::decodeScan(request, 0x1550, scan))
        return kIOReturnBadArgument;
    ieee80211com *ic = fHalService->get80211Controller();
    if (!(ic->ic_if.if_flags & IFF_RUNNING))
        return kIOReturnNotReady;
    const bool up = ic->ic_state == IEEE80211_S_RUN;
    if (scanPending || joinPending || (!up && (ic->ic_flags & IEEE80211_F_BGSCAN)))
        return kIOReturnBusy;
    if (up && (!ic->ic_bss || !ic->ic_bss->ni_port_valid))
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
    SB1_STATUS("channelCount", scan.channelCount);
    SB1_STATUS("scanType", scan.type);
    scanPending = true;
    scanCompleted = false;
    // On this FullMAC HAL S_SCAN is also the idle, disconnected state.
    scanSkipCompletion = false;
    cacheReply = recentNetworks && recentNetworks->prepare(scan, sb1ScanMs(), up);
    if (cacheReply) {
        ic->ic_wcl_scan_requested = false;
        if (up) {
            SB1_COUNT("connectedCache");
            // Refresh independently, never hold WCL while waiting on firmware.
            if (auto hw = instance->marvell()) hw->mwRequestIdleRefresh();
        } else {
            SB1_COUNT("recentCache");
        }
        SB1_COUNT("acceptedCache");
        scanSource->setTimeoutMS(12);
        return kIOReturnSuccess;
    }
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
    SB1_COUNT("acceptedRadio");
    return kIOReturnSuccess;
}

void AirportMarvellSkywalkInterface::finishWCLScan(IOReturn status)
{
    if (!scanPending)
        return;
    cacheReply = false;
    scanPending = false;
    scanCompleted = false;
    scanSource->cancelTimeout();
    fHalService->get80211Controller()->ic_wcl_scan_requested = false;
    SB1_COUNT("completed");
    SB1_STATUS("completion", status);
    IOReturn sent = instance->postMessage(this, AirportWCL::ScanDone, &status, sizeof(status), true);
    SB1_STATUS("donePostStatus", sent);
    if (joinDeferred && status != kIOReturnOffline &&
        !fHalService->get80211Controller()->ic_wcl_mac_reconfig) resumeWCLJoin();
}

void AirportMarvellSkywalkInterface::completeWCLScan()
{
    if (wclStopping || !scanPending) return;
    if (cacheReply && recentNetworks) {
        auto *cache = recentNetworks;
        unsigned delivered = 0;
        for (unsigned k = 0; k < AirportWCL::RecentNetworks::Capacity; ++k) {
            if (wclStopping || !cacheReply || !scanPending) return;
            auto &e = cache->entries[k];
            if (!cache->matches(e)) continue;
            // This is only a ScanResult, never an association/first beacon event.
            IOReturn status = instance->postMessage(this, AirportWCL::ScanResult, &e.meta,
                sizeof(e.meta) + e.meta.ieLength, true);
            if (!status) ++delivered;
            else { SB1_STATUS("cachePostError", status); }
        }
        SB1_STATUS("cacheLastCount", delivered);
        if (delivered) { SB1_COUNT("cacheNonempty"); }
        if (cacheReply && scanPending) finishWCLScan(kIOReturnSuccess);
        return;
    }
    finishWCLScan(scanCompleted ? kIOReturnSuccess : kIOReturnTimeout);
}

IOReturn AirportMarvellSkywalkInterface::beginWCLJoin(apple80211AssocCandidates *request)
{
    AirportWCL::JoinRequest join;
    if (!AirportWCL::decodeJoin(request, 0x2cc, join)) {
        SB1_COUNT("joinDecodeFailed");
        explicit_bzero(&join, sizeof(join));
        return kIOReturnBadArgument;
    }
    return startWCLJoin(join);
}

IOReturn AirportMarvellSkywalkInterface::startWCLJoin(AirportWCL::JoinRequest &join)
{
    auto auth = AirportWCL::classifyLegacyAuth(join);
    bool personal = auth == AirportWCL::LegacyAuth::Personal;
    bool enterprise = auth == AirportWCL::LegacyAuth::Enterprise;
    bool supported = auth != AirportWCL::LegacyAuth::Invalid;
    ieee80211com *ic = fHalService->get80211Controller();
    if (ic->ic_wcl_mac_failed && !ic->ic_wcl_mac_reconfig) {
        SB1_COUNT("joinMacBlocked");
        explicit_bzero(&join, sizeof(join));
        return kIOReturnNotReady;
    }
    if (!supported) { SB1_COUNT("joinAuthUnsupported"); }
    // A station change can overlap the tail of a scan. Hold one request
    // until both the scan and the firmware readback have completed.
    if (supported && !joinPending && (ic->ic_wcl_mac_reconfig || scanPending) &&
        (ic->ic_if.if_flags & IFF_UP)) {
        if (ic->ic_wcl_mac_reconfig) { SB1_COUNT("joinWaitMac"); }
        if (scanPending) { SB1_COUNT("joinWaitScan"); }
        deferredJoin = join;
        memcpy(joinBSSID, join.bssid, sizeof(joinBSSID));
        explicit_bzero(&join, sizeof(join));
        joinDeferred = joinPending = true;
        joinTimer->setTimeoutMS(30000);
        return kIOReturnSuccess;
    }
    if (!supported || !(ic->ic_if.if_flags & IFF_RUNNING) || joinPending || scanPending) {
        explicit_bzero(&join, sizeof(join));
        return !supported ? kIOReturnUnsupported : kIOReturnBusy;
    }
    if (ic->ic_state == IEEE80211_S_RUN || ic->ic_state == IEEE80211_S_AUTH || ic->ic_state == IEEE80211_S_ASSOC)
        leaveWCLNetwork();
    ieee80211_disable_rsn(ic);
    ieee80211_disable_wep(ic);
    explicit_bzero(ic->ic_psk, sizeof(ic->ic_psk));
    clearWCLPMKSA();
    ic->ic_flags &= ~(IEEE80211_F_AUTO_JOIN | IEEE80211_F_PSK);
    ic->ic_wcl_enterprise = enterprise;

    if (personal || enterprise) {
        ieee80211_wpaparams wpa = {};
        wpa.i_enabled = 1;
        if (join.upperAuth & (APPLE80211_AUTHTYPE_WPA | APPLE80211_AUTHTYPE_WPA_PSK))
            wpa.i_protos |= IEEE80211_WPA_PROTO_WPA1;
        if (join.upperAuth & (APPLE80211_AUTHTYPE_WPA2 | APPLE80211_AUTHTYPE_WPA2_PSK |
                              APPLE80211_AUTHTYPE_SHA256_PSK | APPLE80211_AUTHTYPE_SHA256_8021X))
            wpa.i_protos |= IEEE80211_WPA_PROTO_WPA2;
        if (join.upperAuth & (APPLE80211_AUTHTYPE_WPA_PSK | APPLE80211_AUTHTYPE_WPA2_PSK))
            wpa.i_akms |= IEEE80211_WPA_AKM_PSK;
        if (join.upperAuth & (APPLE80211_AUTHTYPE_WPA | APPLE80211_AUTHTYPE_WPA2))
            wpa.i_akms |= IEEE80211_WPA_AKM_8021X;
        if (join.upperAuth & APPLE80211_AUTHTYPE_SHA256_PSK) {
            wpa.i_akms |= IEEE80211_WPA_AKM_SHA256_PSK;
            wpa.i_akms |= IEEE80211_WPA_AKM_PSK;
        }
        if (join.upperAuth & APPLE80211_AUTHTYPE_SHA256_8021X)
            wpa.i_akms |= IEEE80211_WPA_AKM_SHA256_8021X;
        wpa.i_ciphers = IEEE80211_WPA_CIPHER_CCMP | IEEE80211_WPA_CIPHER_TKIP;
        if (join.rsnLength >= 8 && join.rsn[0] == IEEE80211_ELEMID_RSN &&
            join.rsn[4] == 0 && join.rsn[5] == 0x0f && join.rsn[6] == 0xac) {
            if (join.rsn[7] == 2) wpa.i_groupcipher = IEEE80211_WPA_CIPHER_TKIP;
            if (join.rsn[7] == 4) wpa.i_groupcipher = IEEE80211_WPA_CIPHER_CCMP;
        }
        int error = ieee80211_ioctl_setwpaparms(ic, &wpa);
        if (error && error != ENETRESET) {
            explicit_bzero(&join, sizeof(join));
            return kIOReturnBadArgument;
        }
        if (personal) {
            memcpy(ic->ic_psk, join.key, sizeof(ic->ic_psk));
            ic->ic_flags |= IEEE80211_F_PSK;
        } else if (join.keyLength == IEEE80211_PMK_LEN) {
            bool cached = true;
            if (join.upperAuth & (APPLE80211_AUTHTYPE_WPA | APPLE80211_AUTHTYPE_WPA2))
                cached = ieee80211_pmksa_add(ic, IEEE80211_AKM_8021X, join.bssid, join.key, 0) != nullptr;
            if (cached && (join.upperAuth & APPLE80211_AUTHTYPE_SHA256_8021X))
                cached = ieee80211_pmksa_add(ic, IEEE80211_AKM_SHA256_8021X, join.bssid, join.key, 0) != nullptr;
            if (!cached) {
                clearWCLPMKSA();
                explicit_bzero(&join, sizeof(join));
                return kIOReturnNoMemory;
            }
        }
    } else if (auth == AirportWCL::LegacyAuth::Wep) {
        ieee80211_nwkey keys = {};
        keys.i_wepon = IEEE80211_NWKEY_WEP;
        keys.i_defkid = join.keyIndex + 1;
        keys.i_key[join.keyIndex].i_keylen = join.keyLength;
        keys.i_key[join.keyIndex].i_keydat = join.key;
        int error = ieee80211_ioctl_setnwkeys(ic, &keys);
        if (error && error != ENETRESET) {
            explicit_bzero(&join, sizeof(join));
            return kIOReturnBadArgument;
        }
    }
    if (auto hal = instance->marvell()) hal->mwRequestEnterprise(enterprise);
    ic->ic_des_esslen = join.ssidLength;
    memcpy(ic->ic_des_essid, join.ssid, sizeof(ic->ic_des_essid));
    memcpy(ic->ic_des_bssid, join.bssid, 6);
    memcpy(joinBSSID, join.bssid, 6);
    ic->ic_flags |= IEEE80211_F_DESBSSID;
    SB1_COUNT("joinStarted");
    ic->ic_wcl_join_requested = true;
    ic->ic_wcl_scan_requested = false;
    current_authtype_lower = join.lowerAuth;
    current_authtype_upper = join.upperAuth;
    explicit_bzero(&join, sizeof(join));
    wclBssValid = false;
    joinPending = true;
    assocNotified = firstBeaconNotified = portAuthorized = false;
    wclAssociatedBeacons = 0;
    bzero(wclBeaconInfo, sizeof(wclBeaconInfo));
    disassocIsVoluntary = false;
    joinTimer->setTimeoutMS(30000);
    if (ic->ic_newstate(ic, IEEE80211_S_SCAN, -1)) {
        joinPending = false;
        joinTimer->cancelTimeout();
        ic->ic_wcl_join_requested = false;
        ic->ic_des_esslen = 0;
        ic->ic_flags &= ~IEEE80211_F_DESBSSID;
        clearWCLPMKSA();
        ic->ic_wcl_enterprise = false;
        explicit_bzero(ic->ic_psk, sizeof(ic->ic_psk));
        return kIOReturnError;
    }
    return kIOReturnSuccess;
}

void AirportMarvellSkywalkInterface::resumeWCLJoin()
{
    if (!joinDeferred || wclStopping)
        return;
    AirportWCL::JoinRequest join = deferredJoin;
    explicit_bzero(&deferredJoin, sizeof(deferredJoin));
    joinDeferred = joinPending = false;
    joinTimer->cancelTimeout();
    IOReturn status = startWCLJoin(join);
    explicit_bzero(&join, sizeof(join));
    if (status != kIOReturnSuccess) {
        joinPending = true;
        finishWCLJoin(1, 0, status);
    }
}

void AirportMarvellSkywalkInterface::finishWCLJoin(uint16_t status, uint16_t reason, IOReturn driverStatus)
{
    if (!joinPending)
        return;
    AirportWCL::ConnectionEvent event = {};
    event.status = status;
    event.reason = reason;
    memcpy(event.peers[0].bssid, joinBSSID, 6);
    event.peers[0].driverStatus = driverStatus;
    joinPending = false;
    joinDeferred = false;
    explicit_bzero(&deferredJoin, sizeof(deferredJoin));
    joinTimer->cancelTimeout();
    SB1_COUNT("joinCompletions");
    SB1_STATUS("joinStatus", driverStatus);
    SB1_STATUS("joinCode", status);
    SB1_STATUS("joinReason", reason);
    instance->postMessage(this, AirportWCL::ConnectComplete, &event, sizeof(event), true);
    if (status) {
        portAuthorized = false;
        updateWCLLinkQuality(true);
        ieee80211com *ic = fHalService->get80211Controller();
        if (ic->ic_wcl_join_requested) {
            if (auto hal = instance->marvell()) hal->mwCancelAssociation();
        }
        ic->ic_wcl_join_requested = false;
        ic->ic_flags &= ~IEEE80211_F_DESBSSID;
        ic->ic_des_esslen = 0;
        bzero(ic->ic_des_essid, sizeof(ic->ic_des_essid));
        clearWCLPMKSA();
        ic->ic_wcl_enterprise = false;
        explicit_bzero(ic->ic_psk, sizeof(ic->ic_psk));
    }
}

void AirportMarvellSkywalkInterface::wclJoinTimeout(OSObject *owner, IOTimerEventSource *)
{
    auto self = OSDynamicCast(AirportMarvellSkywalkInterface, owner);
    if (self && !self->wclStopping) {
        self->finishWCLJoin(1, 1004, kIOReturnTimeout);
        self->leaveWCLNetwork();
    }
}

IOReturn AirportMarvellSkywalkInterface::leaveWCLNetwork()
{
    ieee80211com *ic = fHalService->get80211Controller();
    portAuthorized = false;
    updateWCLLinkQuality(true);
    joinPending = false;
    joinDeferred = false;
    explicit_bzero(&deferredJoin, sizeof(deferredJoin));
    joinTimer->cancelTimeout();
    if (ic->ic_wcl_join_requested || ic->ic_state > IEEE80211_S_SCAN) {
        if (auto hal = instance->marvell()) hal->mwCancelAssociation();
    }
    ic->ic_wcl_join_requested = false;
    ic->ic_des_esslen = 0; // S_SCAN below must not rejoin a cancelled profile.
    wclAssociatedBeacons = 0;
    wclBssValid = false;
    disassocIsVoluntary = true;
    ic->ic_deauth_reason = IEEE80211_REASON_AUTH_LEAVE;
    if (ic->ic_state > IEEE80211_S_SCAN)
        ieee80211_new_state(ic, IEEE80211_S_SCAN, -1);
    ieee80211_disable_rsn(ic);
    ieee80211_disable_wep(ic);
    explicit_bzero(ic->ic_psk, sizeof(ic->ic_psk));
    clearWCLPMKSA();
    ic->ic_wcl_enterprise = false;
    ic->ic_flags &= ~(IEEE80211_F_PSK | IEEE80211_F_DESBSSID);
    bzero(ic->ic_des_essid, sizeof(ic->ic_des_essid));
    return kIOReturnSuccess;
}

IOReturn AirportMarvellSkywalkInterface::abortWCLJoin()
{
    leaveWCLNetwork();
    instance->postMessage(this, AirportWCL::JoinAbortComplete, nullptr, 0, true);
    return kIOReturnSuccess;
}

void AirportMarvellSkywalkInterface::handleWCLEvent(int code, void *data){
ieee80211com *ic = fHalService->get80211Controller();
    switch (code) {
        case IEEE80211_EVT_MW_MAC_APPLIED:
            ic->ic_wcl_mac_failed = false;
            ic->ic_wcl_mac_reconfig = false;
            SB1_COUNT("macApplied");
            if (joinDeferred && !scanPending) resumeWCLJoin();
            break;
        case IEEE80211_EVT_MW_MAC_FAILED:
            ic->ic_wcl_mac_failed = true;
            ic->ic_wcl_mac_reconfig = false;
            SB1_COUNT("macFailed");
            if (joinDeferred) finishWCLJoin(1, 0, kIOReturnError);
            break;
        case IEEE80211_EVT_COUNTRY_CODE_UPDATE:
            deferWCLCountryUpdate();
            break;
        case IEEE80211_EVT_DRIVER_RESET_BEGIN: {
            portAuthorized = false;
            updateWCLLinkQuality(true);
            if (ic->ic_wcl_mac_reconfig) {
                break;
            }
            uint32_t reset = 0; // Native resetInterfacesBegin.
            instance->postMessage(this, AirportWCL::ResetInterface, &reset, sizeof(reset), true);
            break;
        }
        case IEEE80211_EVT_DRIVER_READY:
        case IEEE80211_EVT_DRIVER_STOPPED: {
            bool ready = code == IEEE80211_EVT_DRIVER_READY;
            if (ready) { SB1_COUNT("ready"); } else { SB1_COUNT("stopped"); }
            if (!ready) {
                finishWCLScan(ic->ic_wcl_mac_reconfig ? kIOReturnAborted : kIOReturnOffline);
                finishWCLJoin(1, 0, kIOReturnOffline);
                if (!(ic->ic_if.if_flags & IFF_UP) && ic->ic_state > IEEE80211_S_SCAN)
                    leaveWCLNetwork();
                portAuthorized = false;
                updateWCLLinkQuality(true);
                if (ic->ic_wcl_join_requested) {
                    if (auto hal = instance->marvell()) hal->mwCancelAssociation();
                }
                ic->ic_wcl_join_requested = false;
                ic->ic_flags &= ~IEEE80211_F_DESBSSID;
                ic->ic_des_esslen = 0;
                bzero(ic->ic_des_essid, sizeof(ic->ic_des_essid));
                clearWCLPMKSA();
                ic->ic_wcl_enterprise = false;
                explicit_bzero(ic->ic_psk, sizeof(ic->ic_psk));
            }
            // Real HAL reset events are independent of the address mailbox.
            // Only an explicit MAC completion may unblock the pending identity.
            if (ready) {
                uint32_t reset = 1; // Native resetInterfacesComplete, only after HAL success.
                instance->postMessage(this, AirportWCL::ResetInterface, &reset, sizeof(reset), true);
            }
            AirportWCL::DriverAvailability event = {};
            event.version = 3;
            event.available = ready;
            event.reason = ready ? 0xe0821803 : 0xe0821804;
            instance->postMessage(this, AirportWCL::DriverAvailable, &event, sizeof(event), true);
            if (ready && !ic->ic_wcl_mac_reconfig && !scanPending)
                resumeWCLJoin();
            break;
        }
        case IEEE80211_EVT_WCL_SCAN_FAILED:
            if (scanPending && !cacheReply) finishWCLScan(kIOReturnError);
            break;
        case IEEE80211_EVT_SCAN_DONE:
            SB1_COUNT("scanEvents");
            if (scanPending && !cacheReply) {
                if (scanSkipCompletion)
                    scanSkipCompletion = false;
                else {
                    scanCompleted = true;
                    scanSource->setTimeoutMS(0);
                }
            }
            break;
        default: break;
}}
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

int statuses[]={kIOReturnSuccess,kIOReturnTimeout,kIOReturnAborted};

int main(){
 Marvell8897 hal={}; Timer timer={},jt={}; Controller ctl={};
 AirportMarvellSkywalkInterface x={&hal,&timer,&ctl,&jt};sink=&x;
 auto &sc=hal.fSoftc;auto &ic=sc.ic;
 ic.ic_state=IEEE80211_S_SCAN;ic.ic_event_handler=evt;
 ic.ic_if.if_flags=IFF_UP;sc.enabled=sc.attached=true;
 apple80211ScanRequest req={};req.blob[0x40]=1;
 EXPECT(x.beginWCLScan(&req)==kIOReturnNotReady);
 sc.radioUp=sc.serviceThread=true;
 hal.mwSyncWCLRunning();EXPECT(!ready && !(ic.ic_if.if_flags&IFF_RUNNING));
 sc.scanDone=sc.radioDegraded=true;
 hal.mwSyncWCLRunning();EXPECT(!ready && !(ic.ic_if.if_flags&IFF_RUNNING));
 sc.radioDegraded=false;
 hal.mwSyncWCLRunning();hal.mwSyncWCLRunning();
 EXPECT(ready==1 && driverAvailable==1 && (ic.ic_if.if_flags&IFF_RUNNING));
 EXPECT(!x.beginWCLScan(&req) && queued==1 && timer.ms==20000);
 EXPECT(x.beginWCLScan(&req)==kIOReturnBusy);
 x.handleWCLEvent(IEEE80211_EVT_SCAN_DONE,nullptr);
 EXPECT(x.scanCompleted && timer.ms==0 && !done);
 x.completeWCLScan();x.completeWCLScan();
 EXPECT(done==1 && !x.scanPending && !ic.ic_wcl_scan_requested && !completion && timer.ms==-1);
 req.blob[0x54]=1;req.blob[0x5c]=36;
 EXPECT(x.beginWCLScan(&req)==kIOReturnUnsupported);
 ic.ic_channels[36].ic_flags=1;req.blob[0x1c]=3;
 EXPECT(!x.beginWCLScan(&req) && queued==2 && !x.scanSkipCompletion);
 x.completeWCLScan();EXPECT(done==2 && completion==kIOReturnTimeout);
 req.blob[0x1c]=33;
 EXPECT(x.beginWCLScan(&req)==kIOReturnBadArgument && queued==2);
 sc.enabled=false;hal.mwSyncWCLRunning();hal.mwSyncWCLRunning();
 EXPECT(stopped==1 && !(ic.ic_if.if_flags&IFF_RUNNING));
 sc.enabled=true;hal.mwSyncWCLRunning();EXPECT(ready==2);
 puts("PASS ready, rescan, busy, completion, channel filter, timeout, invalid data, off/on");
 req={};req.blob[0x40]=1;
 nextError=1;
 EXPECT(x.beginWCLScan(&req)==kIOReturnError && !x.scanPending && !ic.ic_wcl_scan_requested && timer.ms==-1);
 ic.ic_state=IEEE80211_S_AUTH;EXPECT(x.beginWCLScan(&req)==kIOReturnBusy);
 ic.ic_state=IEEE80211_S_ASSOC;EXPECT(x.beginWCLScan(&req)==kIOReturnBusy);
 ic.ic_state=IEEE80211_S_SCAN;
 apple80211AssocCandidates a={};
 a.blob[0x10]=1;a.blob[0x1c]=4;memcpy(a.blob+0x20,"demo",4);
 a.blob[0x214]=1;a.blob[0x21c]=2;a.blob[0x221]=1;
 a.blob[0x14]=8;a.blob[0x44]=32;a.blob[0x48]=6;memset(a.blob+0x50,0x55,32);
 EXPECT(!x.beginWCLScan(&req));
#if VER == 11
 EXPECT(x.beginWCLJoin(&a)==kIOReturnBusy && !x.joinDeferred && !joins);
 puts("Test11 confirmed: join during scan returns busy");return 0;
#else
 for(int status : statuses){
   int n=joins,d=done;
   if(!x.scanPending)EXPECT(!x.beginWCLScan(&req));
   EXPECT(!x.beginWCLJoin(&a) && x.joinDeferred && x.joinPending && jt.ms==30000);
   EXPECT(x.beginWCLJoin(&a)==kIOReturnBusy && !ic.ic_wcl_join_requested && joins==n);
   EXPECT(x.beginWCLScan(&req)==kIOReturnBusy);
   EXPECT(!memcmp(x.deferredJoin.key,a.blob+0x50,32));
   if(status==kIOReturnSuccess){x.handleWCLEvent(IEEE80211_EVT_SCAN_DONE,nullptr);x.completeWCLScan();}
   else if(status==kIOReturnTimeout)x.completeWCLScan();
   else x.finishWCLScan(status);
   x.completeWCLScan();
   EXPECT(joins==n+1 && scanAtJoin==d+1 && done==d+1 && completion==status);
   EXPECT(!x.joinDeferred && x.joinPending && ic.ic_wcl_join_requested && !x.scanPending && jt.ms==30000);
   EXPECT(!memcmp(ic.ic_psk,a.blob+0x50,32) && !memcmp(ic.ic_des_bssid,a.blob+0x21c,6));
   EXPECT(!memcmp(ic.ic_des_essid,"demo",4) && zero(&x.deferredJoin,sizeof(x.deferredJoin)));
   x.leaveWCLNetwork();EXPECT(!x.joinPending && !ic.ic_wcl_join_requested && zero(ic.ic_psk,sizeof(ic.ic_psk)));
 }
 puts("Test14 PASS scan success, timeout and abort each release one deferred join, after ScanDone only");
 int n=joins;
 EXPECT(!x.beginWCLScan(&req) && !x.beginWCLJoin(&a));
 sc.enabled=false;hal.mwSyncWCLRunning();
 EXPECT(!x.joinPending && !x.joinDeferred && !x.scanPending && joins==n && completion==kIOReturnOffline);
 EXPECT(joinDone==1 && joinStatus==kIOReturnOffline && zero(&x.deferredJoin,sizeof(x.deferredJoin)));
 sc.enabled=true;hal.mwSyncWCLRunning();
 EXPECT(!x.joinPending && joins==n);
 EXPECT(!x.beginWCLScan(&req) && !x.beginWCLJoin(&a));
 x.abortWCLJoin();x.finishWCLScan(kIOReturnSuccess);
 EXPECT(aborted==1 && !x.joinPending && !x.joinDeferred && joins==n);
 EXPECT(!x.beginWCLScan(&req) && !x.beginWCLJoin(&a));
 x.wclJoinTimeout(&x,&jt);x.finishWCLScan(kIOReturnSuccess);
 EXPECT(joinDone==2 && joinStatus==kIOReturnTimeout && !x.joinPending && !x.joinDeferred && joins==n);
 EXPECT(!x.beginWCLScan(&req) && !x.beginWCLJoin(&a));
 nextError=1;x.finishWCLScan(kIOReturnSuccess);
 EXPECT(joinDone==3 && joinStatus==kIOReturnError && !x.joinPending && !ic.ic_wcl_join_requested && joins==n+1);
 EXPECT(zero(ic.ic_psk,sizeof(ic.ic_psk)) && zero(&x.deferredJoin,sizeof(x.deferredJoin)));
 puts("Test14 PASS offline, explicit join abort, join timeout, enqueue error and deferred data cleanup");
 n=joins;
 EXPECT(!x.beginWCLScan(&req));
 ic.ic_wcl_mac_reconfig=true;
 EXPECT(!x.beginWCLJoin(&a) && x.joinDeferred);
 hal.mwSyncWCLRunning();
 EXPECT(ic.ic_if.if_flags&IFF_RUNNING);
 x.finishWCLScan(kIOReturnSuccess);x.completeWCLScan();
 EXPECT(joins==n && x.joinDeferred && !ic.ic_wcl_join_requested && jt.ms==30000);
 x.handleWCLEvent(IEEE80211_EVT_DRIVER_READY,nullptr);
 EXPECT(joins==n && ic.ic_wcl_mac_reconfig && x.joinDeferred);
 x.handleWCLEvent(IEEE80211_EVT_MW_MAC_APPLIED,nullptr);
 EXPECT(joins==n+1 && !ic.ic_wcl_mac_reconfig && !ic.ic_wcl_mac_failed);
 x.handleWCLEvent(IEEE80211_EVT_MW_MAC_APPLIED,nullptr);
 EXPECT(joins==n+1 && !x.joinDeferred && x.joinPending && ic.ic_wcl_join_requested);
 x.leaveWCLNetwork();
 EXPECT(!x.beginWCLScan(&req));
 ic.ic_wcl_mac_reconfig=true;
 EXPECT(!x.beginWCLJoin(&a) && x.joinDeferred);
 x.handleWCLEvent(IEEE80211_EVT_SCAN_DONE,nullptr);
 x.handleWCLEvent(IEEE80211_EVT_MW_MAC_APPLIED,nullptr);
 EXPECT(joins==n+1 && x.joinDeferred && x.scanPending && !ic.ic_wcl_mac_reconfig);
 x.completeWCLScan();
 EXPECT(joins==n+2 && !x.joinDeferred && x.joinPending && ic.ic_wcl_join_requested);
 x.leaveWCLNetwork();
 puts("Test14 PASS both MAC/scan completion orders, duplicate callbacks, READY retained");
 n=joins;
 EXPECT(!x.beginWCLScan(&req));
 ic.ic_wcl_mac_reconfig=true;
 EXPECT(!x.beginWCLJoin(&a) && x.joinDeferred);
 x.handleWCLEvent(IEEE80211_EVT_MW_MAC_FAILED,nullptr);
 EXPECT(joins==n && !x.joinDeferred && !x.joinPending && !ic.ic_wcl_mac_reconfig && ic.ic_wcl_mac_failed);
 EXPECT(joinDone==4 && joinStatus==kIOReturnError && zero(&x.deferredJoin,sizeof(x.deferredJoin)));
 x.finishWCLScan(kIOReturnSuccess);
 EXPECT(x.beginWCLJoin(&a)==kIOReturnNotReady && joins==n);
 ic.ic_wcl_mac_reconfig=true;
 EXPECT(!x.beginWCLJoin(&a) && x.joinDeferred);
 x.handleWCLEvent(IEEE80211_EVT_MW_MAC_APPLIED,nullptr);
 EXPECT(joins==n+1 && !x.joinDeferred && x.joinPending && !ic.ic_wcl_mac_failed);
 x.leaveWCLNetwork();
 puts("Test14 PASS failed MAC cancels join, blocks retry until confirmed address");
 n=joins;
 EXPECT(!x.beginWCLScan(&req));
 ic.ic_wcl_mac_reconfig=true;
 EXPECT(!x.beginWCLJoin(&a) && x.joinDeferred);
 sc.enabled=false;hal.mwSyncWCLRunning();
 EXPECT(joins==n && !x.joinDeferred && !x.joinPending && !x.scanPending && !(ic.ic_if.if_flags&IFF_RUNNING));
 EXPECT(joinDone==5 && joinStatus==kIOReturnOffline && zero(&x.deferredJoin,sizeof(x.deferredJoin)));
 x.handleWCLEvent(IEEE80211_EVT_MW_MAC_APPLIED,nullptr);
 x.handleWCLEvent(IEEE80211_EVT_SCAN_DONE,nullptr);
 x.completeWCLScan();
 sc.enabled=true;hal.mwSyncWCLRunning();
 EXPECT(joins==n && !x.joinPending && !ic.ic_wcl_join_requested && (ic.ic_if.if_flags&IFF_RUNNING));
 puts("Test14 PASS late MAC and scan callbacks after stop cannot resurrect a cancelled join");
 // Exercise the actual WCL request, async completion and abort paths.
 sc.enabled=true;hal.mwSyncWCLRunning();x.leaveWCLNetwork();
 ic.ic_state=IEEE80211_S_SCAN; ic.ic_flags=0;ic.ic_wcl_mac_failed=ic.ic_wcl_mac_reconfig=false;
 req={};req.blob[0x40]=1;
 static AirportWCL::RecentNetworks cache={}; x.recentNetworks=&cache;
 AirportWCL::BeaconMetadata md={};uint8_t ie[]={31,0};
 md.ieLength=sizeof(ie);md.channel=36;md.ssidLength=4;memcpy(md.ssid,"demo",4);md.bssid[0]=2;md.bssid[5]=5;
 EXPECT(cache.save(md,ie,now));ie[0]=42;EXPECT(cache.save(md,ie,now));ie[0]=13;
 int q0=queued, d0=done;
 EXPECT(!x.beginWCLScan(&req) && timer.ms==12 && x.cacheReply && !ic.ic_wcl_scan_requested && queued==q0);
 x.completeWCLScan();x.completeWCLScan();EXPECT(results==1 && done==d0+1 && byteSeen==42);
 now+=8501;EXPECT(!x.beginWCLScan(&req) && timer.ms==20000 && !x.cacheReply && queued==q0+1);
 x.handleWCLEvent(IEEE80211_EVT_WCL_SCAN_FAILED,nullptr);
 EXPECT(done==d0+2 && !x.scanPending && completion==kIOReturnError);
 TestBss bss={1};ic.ic_bss=&bss;ic.ic_state=IEEE80211_S_RUN;
 req.blob[0x54]=1;req.blob[0x5c]=36;req.blob[0x1c]=4;memcpy(req.blob+0x20,"demo",4);
 EXPECT(!x.beginWCLScan(&req) && hints==1 && x.cacheReply);x.completeWCLScan();
 EXPECT(results==2 && !x.scanPending && done==d0+3 && ic.ic_state==IEEE80211_S_RUN);
 req.blob[0x20]='X';EXPECT(!x.beginWCLScan(&req));x.completeWCLScan();EXPECT(results==2 && done==d0+4);
 req.blob[0x20]='d';req.blob[0x14]=6;EXPECT(!x.beginWCLScan(&req));x.completeWCLScan();EXPECT(results==2);
 memset(req.blob+0x14,255,6);ic.ic_channels[1].ic_flags=1;req.blob[0x5c]=1;
 EXPECT(!x.beginWCLScan(&req));x.completeWCLScan();EXPECT(results==2);
 req.blob[0x5c]=36;EXPECT(!x.beginWCLScan(&req));x.finishWCLScan(kIOReturnAborted);x.completeWCLScan();EXPECT(results==2);
 now+=240000;EXPECT(!x.beginWCLScan(&req));x.completeWCLScan();EXPECT(results==2 && !completion);
 bss.ni_port_valid=0;EXPECT(x.beginWCLScan(&req)==kIOReturnBusy);
 bss.ni_port_valid=1;md.ieLength=0x801;EXPECT(!cache.save(md,ie,now));
 md.ieLength=2;md.bssid[0]=3;EXPECT(!cache.save(md,ie,now));
 md.bssid[0]=2;for(unsigned k=0;k<50;k++){md.bssid[5]=k;EXPECT(cache.save(md,ie,++now));}
 EXPECT(!x.beginWCLScan(&req));x.completeWCLScan();EXPECT(results==34 && queued==q0+1);
 puts("Test14 PASS cached scan TTL, copy, duplicate, abort, failure, stale, port, 32-entry bound, channel and peer filtering");

 return 0;
#endif
}
