
// Test14 association callback regression. Built with -I AirportMarvell/WCL.
// Real driver excerpts with mock network, timers, and serialized IOKit callbacks.
#include "WCL.hpp"
#include <stdio.h>
#define AIRPORT_WCL 1
#define EXPECT(x) do{if(!(x)){printf("FAIL %s at %d\n",#x,__LINE__);return 1;}}while(0)
#define SB1_COUNT(x) ((void)0)
#define SB1_STATUS(x,y) ((void)0)
#define IEEE80211_ADDR_EQ(x,y) (memcmp(x,y,6)==0)
#define MWLOG(...) ((void)0)
#define explicit_bzero(p,n) memset(p,0,n)
#define bzero(p,n) memset(p,0,n)
enum {IEEE80211_F_DESBSSID=8,IEEE80211_EVT_STA_ASSOC_DONE=1, IEEE80211_EVT_BEACON=5,IEEE80211_S_RUN=4,LINK_STATE_UP=1,
  MW8897_IE_CACHE_SLOTS=1,kIOReturnSuccess=0,kIOReturnError=1};
using IOReturn=int;
using UInt32=uint32_t;
struct Node {uint8_t ni_bssid[6];int ni_port_valid;};
struct ieee80211_beacon_event{Node *node;const uint8_t *ies;unsigned length;const uint8_t *frame;int frame_length;};
struct ieee80211com{
 Node *ic_bss;int ic_state,ic_assoc_status,ic_mgt_timer,ic_flags,ic_des_esslen;uint8_t ic_des_essid[32];
 bool ic_wcl_join_requested,ic_wcl_enterprise;
 uint8_t ic_des_bssid[6],ic_psk[32];
 void (*ic_event_handler)(ieee80211com*,int,void*);
};
void ieee80211_set_link_state(ieee80211com *,int);
int legacy;
void itlwm_post_rsn_done(void*){legacy++;}
void itlwm_post_ssid_changed(void*){legacy+=2;}
void itlwm_post_assoc_done(void*){legacy++;}
struct Marvell8897{
    void mwCancelAssociation(){}
 struct Softc {ieee80211com ic;unsigned assocAid,assocStatus,ieCount; uint8_t ieBssid[1][6],ieBuf[1][16];unsigned ieLen[1];} fSoftc;
 ieee80211com *get80211Controller(){return &fSoftc.ic;}
 void* getController(){return nullptr;}
 void mwTrace(const char*){}
 void associated();
 void port(bool);
};
struct Timer{void cancelTimeout(){}};
struct Controller{
 int messages[32],count;
    Marvell8897 *marvell(){return nullptr;}
 int postMessage(void*,int msg,void*,size_t,bool){messages[count++]=msg;return 0;}
};
struct AirportMarvellSkywalkInterface{
 Marvell8897 *fHalService;Controller *instance;Timer *joinTimer;
 bool joinPending,assocNotified,firstBeaconNotified,wclBssValid,wclLinkIndicated,wclStopping,portAuthorized,joinDeferred;
 uint8_t joinBSSID[6],deferredJoin[16];
 void clearWCLPMKSA(){}
 void updateWCLLinkQuality(bool){}
 void handleWCLEvent(int,void*);
 void handleWCLLink(bool);
 void finishWCLJoin(uint16_t,uint16_t,IOReturn);
};
AirportMarvellSkywalkInterface *sink;
void notify(ieee80211com*,int code,void *data){sink->handleWCLEvent(code,data);}
void ieee80211_set_link_state(ieee80211com *ic,int state){sink->handleWCLLink(state==LINK_STATE_UP && ic->ic_bss->ni_port_valid);}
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

void AirportMarvellSkywalkInterface::handleWCLLink(bool up)
{
    if (wclStopping)
        return;
    portAuthorized = up;
    if (!up && wclLinkIndicated) {
        AirportWCL::LinkStatusEvent event = {};
        memcpy(event.bssid, joinBSSID, sizeof(event.bssid));
        event.reason = 255;
        wclLinkIndicated = false;
        wclBssValid = false;
        instance->postMessage(this, AirportWCL::LinkStatus, &event, sizeof(event), true);
    }
    if (up && joinPending && firstBeaconNotified)
        finishWCLJoin(0, 0, kIOReturnSuccess);
    updateWCLLinkQuality(true);
}

void AirportMarvellSkywalkInterface::handleWCLEvent(int code,void *data){auto ic=fHalService->get80211Controller();switch(code){
case IEEE80211_EVT_STA_ASSOC_DONE:
            if (joinPending && !joinDeferred && !assocNotified) {
                SB1_COUNT("assocEvents");
                AirportWCL::AssociationEvent event = {};
                event.status = ic->ic_assoc_status;
                memcpy(event.bssid, joinBSSID, 6);
                event.driverStatus = event.status ? kIOReturnError : kIOReturnSuccess;
                assocNotified = !event.status;
                instance->postMessage(this, AirportWCL::AssocComplete, &event, sizeof(event), true);
                if (event.status)
                    finishWCLJoin(event.status, 0, kIOReturnError);
            }
            break;
        case IEEE80211_EVT_BEACON:{auto beacon=static_cast<ieee80211_beacon_event*>(data);wclBssValid=beacon && beacon->length>0;
            if (joinPending && assocNotified && !firstBeaconNotified &&
                IEEE80211_ADDR_EQ(beacon->node->ni_bssid, joinBSSID)) {
                AirportWCL::FirstBeaconEvent event = {};
                memcpy(event.peer.bssid, joinBSSID, 6);
                if (!wclBssValid)
                    break;
                firstBeaconNotified = true;
                AirportWCL::LinkStatusEvent link = {};
                memcpy(link.bssid, joinBSSID, sizeof(link.bssid));
                link.up = 1;
                link.reason = 255;
                wclLinkIndicated = true;
                instance->postMessage(this, AirportWCL::LinkStatus, &link, sizeof(link), true);
                instance->postMessage(this, AirportWCL::FirstBeacon, &event, sizeof(event), true);
                if (portAuthorized)
                    finishWCLJoin(0, 0, kIOReturnSuccess);
            }
            break;
        }
        }}
void Marvell8897::associated(){auto ic=&fSoftc.ic;
#ifdef AIRPORT_WCL
    if (ic->ic_event_handler && ic->ic_wcl_join_requested && ic->ic_bss &&
        fSoftc.assocAid && !fSoftc.assocStatus &&
        IEEE80211_ADDR_EQ(ic->ic_bss->ni_bssid, ic->ic_des_bssid)) {
        // FullMAC went directly AUTH -> RUN, skipping net80211's ASSOC timer cleanup.
        ic->ic_mgt_timer = 0;
        ic->ic_assoc_status = 0;
        ic->ic_event_handler(ic, IEEE80211_EVT_STA_ASSOC_DONE, nullptr);
        for (UInt32 i = 0; i < fSoftc.ieCount && i < MW8897_IE_CACHE_SLOTS; ++i) {
            if (!IEEE80211_ADDR_EQ(fSoftc.ieBssid[i], ic->ic_bss->ni_bssid) ||
                !fSoftc.ieLen[i] || fSoftc.ieLen[i] > sizeof(fSoftc.ieBuf[i])) continue;
            ieee80211_beacon_event selected = {ic->ic_bss, fSoftc.ieBuf[i],
                                               fSoftc.ieLen[i], nullptr, 0};
            ic->ic_event_handler(ic, IEEE80211_EVT_BEACON, &selected);
            break;
        }
    }
    if (ic->ic_bss && ic->ic_bss->ni_port_valid)
#endif
        ieee80211_set_link_state(ic, LINK_STATE_UP);
    MWLOG("assoc-thread: associated, aid=0x%04x -> S_RUN", fSoftc.assocAid);

#ifndef AIRPORT_WCL
    itlwm_post_ssid_changed(getController());
    itlwm_post_assoc_done(getController());
#endif
    // On WCL the gated association and beacon events above already own
    // notification. A second direct interface post from this worker can
    // panic in IO80211Glue::sendIOUCToWcl (25B78, Test12 +0x393).
    mwTrace("association complete");

}

void Marvell8897::port(bool up){auto ic=&fSoftc.ic;ic->ic_bss->ni_port_valid=up;
#ifdef AIRPORT_WCL
    if (up && ic->ic_state == IEEE80211_S_RUN && ic->ic_bss->ni_port_valid)
        ieee80211_set_link_state(ic, LINK_STATE_UP);
#else
    if (up) itlwm_post_rsn_done(getController());
#endif
}

int main(){
 for (int mode=0;mode<4;mode++){
  Timer timer={};Controller controller={};Marvell8897 hal={};Node node={};AirportMarvellSkywalkInterface x={};
  legacy=0;sink=&x;x.instance=&controller;x.joinTimer=&timer;x.fHalService=&hal;x.joinPending=true;
  auto &s=hal.fSoftc;s.ic.ic_bss=&node;s.ic.ic_state=IEEE80211_S_RUN;s.ic.ic_event_handler=notify;
  s.ic.ic_wcl_join_requested=true;s.assocAid=1;s.ieCount=1;s.ieLen[0]=2;
  if(mode==1)node.ni_port_valid=1;
  if(mode==2)s.ieBssid[0][5]=1;
  if(mode==3)s.ic.ic_wcl_join_requested=false;
  s.ic.ic_mgt_timer=5;hal.associated();
#if VER==14
  EXPECT(s.ic.ic_mgt_timer==(mode==3?5:0));
#endif
#if VER == 12
  EXPECT(legacy==3);
#else
  EXPECT(legacy==0);
#endif
  if(mode==3){EXPECT(controller.count==0);continue;}
  EXPECT(controller.messages[0]==AirportWCL::AssocComplete);
  if(mode==2){hal.port(true);EXPECT(controller.count==1 && x.joinPending);continue;}
  EXPECT(controller.messages[1]==AirportWCL::LinkStatus && controller.messages[2]==AirportWCL::FirstBeacon);
  if(mode==0){EXPECT(controller.count==3 && x.joinPending);hal.port(true);}
  EXPECT(controller.count==4 && controller.messages[3]==AirportWCL::ConnectComplete && !x.joinPending);
  hal.port(true);EXPECT(controller.count==4);
#if VER == 12
  EXPECT(legacy>=4);
#else
  EXPECT(legacy==0);
#endif
 }
 printf("Test%d PASS %s, correct WCL association, first beacon, link and single completion; wrong peer and cancelled cases passed\n",VER,VER==12?"reproduced redundant legacy posts":"no legacy posts");
}
