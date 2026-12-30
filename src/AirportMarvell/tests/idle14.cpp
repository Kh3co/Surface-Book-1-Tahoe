
#include <stdio.h>
#include <stdint.h>
using UInt64=uint64_t;
using UInt32=uint32_t;
#define AIRPORT_WCL 1
#define MWLOG(...) ((void)0)
#define EXPECT(x) do{if(!(x)){printf("FAIL %s at %d\n",#x,__LINE__);return 1;}}while(0)
enum {MwStaScanIdle,MwStaScanLegacy,MwStaScanBg,MwStaScanExt,IEEE80211_S_RUN=4,IEEE80211_F_BGSCAN=1,IEEE80211_F_ASCAN=2};
struct MwSta {
  unsigned scan=0,scanEpoch=0,gen=2,scanCancelled=0,abortScan=0;
  bool controlPending() const {return false;}
  unsigned session() const {return gen;}
};
struct Marvell8897 {
  struct {
    MwSta sta;
    struct {bool stopped=false;} commands;
    UInt32 idleRefreshEpoch=0,refreshEpoch=0,idleRefreshes=0;
    UInt64 lastScanMs=10000,assocDoneMs=80000,idleRefreshMs=0,extScanHoldUntil=0;
    unsigned scanSeenCount=0,scanSsidPendCount=0,scanCount=0,assocAid=3,bgReqs=0;
    bool resumeReinit=false,resumeInitActive=false,serviceStop=false,refreshPending=false,
        joinPending=false,assocPending=false,chipGate=false,radioDegraded=false,scanKeepLink=false,
        scanWanted=false,refreshWanted=false,bgScanPending=false,enabled=true,linkLostPending=false,
        extScanOn=true,extScanBg=true,scanRefreshOff=false;
    struct {
       struct Node {bool ni_port_valid=true;} node,*ic_bss=&node;
       bool ic_wcl_join_requested=true,ic_wcl_scan_requested=false;
       unsigned ic_state=IEEE80211_S_RUN,ic_flags=0,ic_mgt_timer=0,ic_des_esslen=0;
    } ic;
  } fSoftc;
  UInt64 now=100000;
  int queued=0,deauth=0,bg=0,other=0;
  bool busy=false,turnOff=false;
  UInt64 mwAbsMs(){return now;}
  bool hwStartRefreshThread(){++queued; return true;}
  bool mwRefreshBlocked(){return busy;}
  bool mwStopScheduledScan(){return true;}
  bool mwDeauthCurrent(){++deauth;return true;}
  bool hwScanBg(UInt64){++bg;if(turnOff)fSoftc.enabled=false;return true;}
  bool hwScanExt(UInt64){++other;return true;}
  bool mwScanLegacy(UInt64){++other;return true;}
  void mwSignalWork(){}
  void mwRequestIdleRefresh(); void mwScheduleScan(); bool mwScanLive(); bool hwScan(bool,bool);
  void request(){mwRequestIdleRefresh();mwScheduleScan();}
};
void
Marvell8897::mwRequestIdleRefresh()
{
    // The WCL gate only posts a hint. A stale hint cannot follow a new station.
    const UInt32 epoch = fSoftc.sta.session();
    if (epoch) __atomic_store_n(&fSoftc.idleRefreshEpoch, epoch, __ATOMIC_RELEASE);
}
void
Marvell8897::mwScheduleScan()
{
    if (fSoftc.serviceStop || fSoftc.refreshPending || fSoftc.joinPending || fSoftc.assocPending ||
        fSoftc.chipGate || fSoftc.sta.scan || fSoftc.sta.controlPending()) return;
#ifdef AIRPORT_WCL
    const UInt32 hint = __atomic_exchange_n(&fSoftc.idleRefreshEpoch, 0u, __ATOMIC_ACQ_REL);
    if (fSoftc.assocAid) {
        // Only an explicit request on a quiet, authorized link may trigger the
        // existing keep-link path. Do not arm a recurring off-channel scan.
        fSoftc.scanWanted = fSoftc.refreshWanted = 0;
        if (!hint || hint != fSoftc.sta.session() || !fSoftc.enabled ||
            !fSoftc.ic.ic_wcl_join_requested || fSoftc.linkLostPending ||
            !fSoftc.extScanOn || !fSoftc.extScanBg || fSoftc.scanRefreshOff ||
            fSoftc.ic.ic_state != IEEE80211_S_RUN || fSoftc.ic.ic_mgt_timer ||
            !fSoftc.ic.ic_bss || !fSoftc.ic.ic_bss->ni_port_valid ||
            (fSoftc.ic.ic_flags & IEEE80211_F_BGSCAN)) return;
        const UInt64 now = mwAbsMs();
        if ((fSoftc.lastScanMs && now - fSoftc.lastScanMs < 90000) ||
            (fSoftc.idleRefreshMs && now - fSoftc.idleRefreshMs < 90000) ||
            (fSoftc.assocDoneMs && now - fSoftc.assocDoneMs < 15000) ||
            now < fSoftc.extScanHoldUntil || mwRefreshBlocked()) return;
        fSoftc.refreshEpoch = hint;
        if (hwStartRefreshThread()) {
            fSoftc.idleRefreshMs = now;
            ++fSoftc.idleRefreshes;
        } else fSoftc.refreshEpoch = 0;
        return;
    }
    fSoftc.refreshEpoch = 0;
    if (!fSoftc.enabled || !fSoftc.ic.ic_wcl_scan_requested) {
        fSoftc.scanWanted = fSoftc.refreshWanted = 0;
        return;
    }
#endif
    bool bg = (fSoftc.ic.ic_flags & IEEE80211_F_BGSCAN) != 0;
    if (bg && (!fSoftc.assocAid || !fSoftc.extScanOn || fSoftc.scanRefreshOff)) {
        fSoftc.ic.ic_flags &= ~IEEE80211_F_BGSCAN;
        fSoftc.ic.ic_flags |= IEEE80211_F_ASCAN;
        ++fSoftc.bgReqs;
        bg = false;
    }
    if (!bg && !fSoftc.scanWanted && !fSoftc.refreshWanted) return;
    if (!fSoftc.assocAid && fSoftc.ic.ic_des_esslen) {
        fSoftc.scanWanted = fSoftc.refreshWanted = 0;
        return;
    }
    if (fSoftc.scanRefreshOff || (fSoftc.assocAid && !fSoftc.extScanOn)) {
        fSoftc.scanWanted = fSoftc.refreshWanted = 0;
        return;
    }
    if (fSoftc.extScanHoldUntil && mwAbsMs() < fSoftc.extScanHoldUntil &&
        fSoftc.assocAid) return;
    const bool deferred = fSoftc.refreshWanted;
    if (bg) fSoftc.bgScanPending = 1;
    if (!hwStartRefreshThread()) {
        if (bg) fSoftc.bgScanPending = 0;
        return;
    }
    fSoftc.scanWanted = 0;
    if (bg) ++fSoftc.bgReqs;
    if (deferred) MWLOG("refresh: served the deferred scan request");
}
bool
Marvell8897::mwScanLive()
{
    const MwSta &s = fSoftc.sta;
#ifdef AIRPORT_WCL
    if (s.scan == MwStaScanBg && fSoftc.refreshEpoch &&
        (!fSoftc.enabled || fSoftc.ic.ic_state != IEEE80211_S_RUN ||
         !fSoftc.ic.ic_wcl_join_requested || s.session() != fSoftc.refreshEpoch)) return false;
#endif
    return !s.abortScan && !fSoftc.commands.stopped && !fSoftc.radioDegraded &&
           (!fSoftc.resumeReinit || fSoftc.resumeInitActive) &&
           s.scanEpoch == s.session() &&
           (s.scan == MwStaScanLegacy || (!fSoftc.linkLostPending &&
            !fSoftc.joinPending && !fSoftc.assocPending && fSoftc.assocAid));
}
bool
Marvell8897::hwScan(bool full, bool refreshOnly)
{
    (void)full;
    MwSta &sta = fSoftc.sta;
    if (sta.scan || (fSoftc.resumeReinit && !fSoftc.resumeInitActive) ||
        fSoftc.radioDegraded || fSoftc.commands.stopped) return false;
    const bool connected = fSoftc.assocAid && fSoftc.scanKeepLink && fSoftc.extScanOn;
    if (!mwStopScheduledScan()) return false;
    // Refreshes never disassociate a live peer, even if power changes raced scheduling.
    if (refreshOnly && fSoftc.assocAid && !connected) return false;
    if (refreshOnly && fSoftc.refreshEpoch &&
        (!connected || fSoftc.refreshEpoch != sta.session())) return false;
    if (!refreshOnly && !connected && fSoftc.assocAid && !mwDeauthCurrent()) return false;
    const UInt64 start = mwAbsMs();
    sta.scanEpoch = sta.session();
    sta.abortScan = 0;
    sta.scan = connected ? (fSoftc.extScanBg ? MwStaScanBg : MwStaScanExt) : MwStaScanLegacy;
    ++fSoftc.scanCount;
    fSoftc.scanSeenCount = fSoftc.scanSsidPendCount = 0;
    const bool ok = sta.scan == MwStaScanBg ? hwScanBg(start) :
                    sta.scan == MwStaScanExt ? hwScanExt(start) : mwScanLegacy(start);
    const bool live = mwScanLive();
    if (!live) ++sta.scanCancelled;
    sta.scan = MwStaScanIdle;
    mwSignalWork();
    return ok && live;
}
int main(){
  Marvell8897 m; auto &f=m.fSoftc;
  m.mwScheduleScan(); EXPECT(!m.queued);
  m.now=99999; m.request(); EXPECT(!m.queued);
  m.now=100000; f.assocDoneMs=85001; m.request(); EXPECT(!m.queued);
  f.assocDoneMs=85000; m.busy=true; m.request(); EXPECT(!m.queued);
  m.busy=false; f.ic.node.ni_port_valid=false; m.request(); EXPECT(!m.queued);
  f.ic.node.ni_port_valid=true; m.mwRequestIdleRefresh(); ++f.sta.gen;m.mwScheduleScan(); EXPECT(!m.queued);
  m.request(); EXPECT(m.queued==1 && f.refreshEpoch==f.sta.gen);
  m.request(); EXPECT(m.queued==1);
  EXPECT(!m.hwScan(false,true)); EXPECT(!m.deauth && !m.other && !m.bg);
  f.scanKeepLink=true; EXPECT(m.hwScan(false,true)); EXPECT(m.bg==1);
  ++f.sta.gen; EXPECT(!m.hwScan(false,true)); EXPECT(m.bg==1);
  m.now+=89999; m.request(); EXPECT(m.queued==1);
  ++m.now; m.request(); EXPECT(m.queued==2);
  m.turnOff=true; EXPECT(!m.hwScan(false,true)); EXPECT(f.sta.scanCancelled==1);
  EXPECT(!m.other && !m.deauth && m.bg==2);
  f.enabled=true; f.assocAid=0; f.scanWanted=true; m.mwScheduleScan(); EXPECT(!f.scanWanted && m.queued==2);
  f.ic.ic_wcl_scan_requested=true; f.scanWanted=true; m.mwScheduleScan(); EXPECT(m.queued==3);
  puts("PASS idle refresh bounds, traffic/load and port gating, duplicate/stale generation, no deauth, toggle cancel, foreground only on demand");
}
