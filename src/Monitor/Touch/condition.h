// SPDX-License-Identifier: GPL-2.0-or-later
// SB1: condition a single 0x40 touch frame; no logging, no input from other devices.
#include <stdint.h>
#include <string.h>
#include <math.h>
typedef struct { int x,y; } SBPoint;
enum { SB_WAIT, SB_PAN, SB_PINCH, SB_LIFT };
typedef struct {
    SBPoint primary,secondary,anchor,lastSingle,originA,originB,lastA,lastB,offsetA,offsetB,solo;
    unsigned primaryCount,secondCount,mode,miss,single,confirmed,rebase,bridged;
    uint64_t soloAt,candidateSince,last,lastPair,singleSince;
} TouchState;
static unsigned distance2(SBPoint a,SBPoint b) {
    int x=a.x-b.x,y=(a.y-b.y)*2/3;
    return (unsigned)(x*x+y*y);
}
static int edge(SBPoint a){return a.y<1230||a.y>31538||a.x<780||a.x>31988;}
static int near(SBPoint a,SBPoint b,unsigned dist){return distance2(a,b)<=dist*dist;}
static int closest(const SBPoint *p,int n,SBPoint ref,int skip) {
    int best=-1;
    for(int i=0;i<n;i++) {
        if(i==skip)continue;
        if(best<0 || distance2(p[i],ref)<distance2(p[best],ref))best=i;
    }
    return best;
}
static void emit(uint8_t *out,unsigned i,SBPoint p) {
    uint8_t *v=out+1+5*i;
    v[0]=(uint8_t)(1+2*i);
    v[1]=(uint8_t)p.x;v[2]=(uint8_t)(p.x>>8);
    v[3]=(uint8_t)p.y;v[4]=(uint8_t)(p.y>>8);
    out[51]=(uint8_t)(i+1);
}
static SBPoint centre(SBPoint a,SBPoint b) {
    return (SBPoint){(a.x+b.x)/2,(a.y+b.y)/2};
}
static int clamp(int x,int lo,int hi) {return x<lo ? lo : x>hi ? hi : x;}
static void sendPair(TouchState *t,uint8_t *out) {
    emit(out,0,t->lastA);emit(out,1,t->lastB);
}
static SBPoint shifted(SBPoint p,SBPoint delta) {
    return (SBPoint){clamp(p.x+delta.x,0,32767),clamp(p.y+delta.y,0,32767)};
}
// Once the fingers move together, keep their spacing constant. Native
// pinch recognizers otherwise interpret panel jitter as a change in scale.
static void movePair(TouchState *t,uint8_t *out) {
    SBPoint a=t->primary,b=t->secondary;
    if(t->mode==SB_PAN) {
        SBPoint mid=centre(a,b);
        int dx=t->originB.x-t->originA.x,dy=t->originB.y-t->originA.y;
        double span=sqrt(distance2(t->originA,t->originB));
        // Give the emulated trackpad enough separation for close parallel
        // fingers. The centre still travels the full physical displacement.
        if(span>0 && span<2200) {
            dx=(int)(dx*2200.0/span);dy=(int)(dy*2200.0/span);
        }
        a.x=clamp(mid.x-dx/2,dx<0?-dx:0,dx>0?32767-dx:32767);
        a.y=clamp(mid.y-dy/2,dy<0?-dy:0,dy>0?32767-dy:32767);
        b=(SBPoint){a.x+dx,a.y+dy};
    }
    // Skip the displacement accumulated during a longer merge. Rebase
    // against output coordinates so consecutive merges never double-shift.
    if(t->rebase) {
        t->offsetA=(SBPoint){t->lastA.x-a.x,t->lastA.y-a.y};
        t->offsetB=(SBPoint){t->lastB.x-b.x,t->lastB.y-b.y};
        t->rebase=0;
    }
    t->lastA=shifted(a,t->offsetA);
    t->lastB=shifted(b,t->offsetB);
    sendPair(t,out);
}
// For a short merge in a recognized pan, follow coherent changes of
// the *remaining* point, without guessing velocity or emitting one finger.
static void bridgePan(TouchState *t,SBPoint v,uint64_t ms) {
    if (t->soloAt && ms-t->soloAt<=36 && near(v,t->solo,590)) {
        int dx=v.x-t->solo.x,dy=v.y-t->solo.y;
        if(dx || dy) {
            int minX=t->lastA.x<t->lastB.x?t->lastA.x:t->lastB.x;
            int maxX=t->lastA.x+t->lastB.x-minX;
            int minY=t->lastA.y<t->lastB.y?t->lastA.y:t->lastB.y;
            int maxY=t->lastA.y+t->lastB.y-minY;
            SBPoint d={clamp(dx,-minX,32767-maxX),clamp(dy,-minY,32767-maxY)};
            t->lastA=shifted(t->lastA,d);t->lastB=shifted(t->lastB,d);
            t->bridged=1;
        }
    }
    t->soloAt=ms;t->solo=v;
}
static void trackPair(TouchState *t,const SBPoint *p,int n,uint64_t ms,uint8_t *out) {
    // Match both IDs jointly. A single remaining contact may be either one.
    uint64_t gap=ms-t->lastPair;
    if(gap>130){t->mode=SB_LIFT;return;}
    int a=-1,b=-1;
    unsigned radius=gap>60 ? 5200 : 2200;
    unsigned best=~0u;
    for(int i=0;i<n;i++)for(int j=0;j<n;j++) {
        if(i==j || !near(p[i],t->primary,radius) || !near(p[j],t->secondary,radius))continue;
        unsigned d=distance2(p[i],t->primary)+distance2(p[j],t->secondary);
        if(d<best){a=i;b=j;best=d;}
    }
    if(a<0) {
        if(n==1 && t->mode==SB_PAN && !edge(p[0]) &&
           (near(p[0],t->primary,4500)||near(p[0],t->secondary,4500)))
            bridgePan(t,p[0],ms);
        else t->soloAt=0;
        sendPair(t,out);
        return;
    }
    t->rebase=gap>60 || t->bridged;
    t->soloAt=0;t->bridged=0;
    t->lastPair=ms;
    t->primary=p[a];t->secondary=p[b];
    movePair(t,out);
}
static void considerPair(TouchState *t,SBPoint next,uint64_t ms) {
    int dx=next.x-t->primary.x;
    int column=dx>=-350 && dx<=350;
    int mirror=column && edge(next) && !near(t->primary,next,4600);
    if(mirror || near(t->primary,next,480)) {
        t->secondCount=0;
        return;
    }
    if(!t->secondCount || !near(t->secondary,next,2200)) {
        t->secondCount=0;t->candidateSince=ms;
        t->originA=t->primary;t->originB=next;
    }
    t->secondary=next;++t->secondCount;
    unsigned need=(column || edge(t->secondary))?74:30;
    if(t->secondCount>=4 && ms-t->candidateSince>=need) {
        t->confirmed=1;t->lastPair=ms;
        double travel=sqrt(distance2(centre(t->originA,t->originB),centre(t->primary,t->secondary)));
        double spread=fabs(sqrt(distance2(t->originA,t->originB))-sqrt(distance2(t->primary,t->secondary)));
        // 115 X units per mm. Hold stationary pairs back so macOS
        // never sees a two-finger tap when both landed together.
        if(spread>=195 && spread>travel*1.4)t->mode=SB_PINCH;
        else if(travel>=140)t->mode=SB_PAN;
        // A staggered landing can leave a pending single in the HID
        // driver. Cancel that before the 650 ms long-press deadline.
        else if(t->single && ms-t->singleSince>=420)t->mode=SB_PINCH;
    }
}
static void condition(TouchState *t,const uint8_t *r,uint64_t ms,uint8_t *out) {
    memset(out,0,52);out[0]=0x40;
    SBPoint p[10];int n=0;
    for(unsigned i=0;i<r[51] && i<10;i++){
        const uint8_t *a=r+1+5*i;
        if(!(a[0]&1))continue;
        SBPoint v={a[1]+(a[2]<<8),a[3]+(a[4]<<8)};
        if(v.x<32768 && v.y<32768)p[n++]=v;
    }
    if(!n) {
        *t=(TouchState){0};
        return;
    }
    if(t->primaryCount && ms-t->last>180) {
        unsigned keep=t->confirmed;
        *t=(TouchState){.mode=keep?SB_LIFT:SB_WAIT};
        return;
    }
    t->last=ms;
    if(t->mode==SB_LIFT) {
        // Never turn the surviving finger into a tap. Two fresh contacts
        // may begin a new gesture after the normal stability/motion tests.
        if(n<2)return;
        *t=(TouchState){.confirmed=1,.last=ms};
    }
    if(t->mode==SB_PAN || t->mode==SB_PINCH) {
        trackPair(t,p,n,ms,out);
        return;
    }
    int i=0;
    if(!t->primaryCount) {
        while(i+1<n && edge(p[i]))i++;
        t->anchor=t->primary=p[i];
    } else {
        i=closest(p,n,t->primary,-1);
        if(!near(p[i],t->primary,3050)) {
            if(++t->miss<=2) {
                if(t->single)emit(out,0,t->primary);
            }else {
                unsigned keep=t->confirmed;
                *t=(TouchState){.mode=keep?SB_LIFT:SB_WAIT};
            }
            return;
        }
        t->miss=0;
        t->primary=p[i];
    }
    ++t->primaryCount;
    if(n>=2) {
        int j=closest(p,n,t->secondCount?t->secondary:t->primary,i);
        considerPair(t,p[j],ms);
        if(t->mode!=SB_WAIT) {
            movePair(t,out);
            return;
        }
    } else {
        t->secondCount=0;
    }
    if(t->primaryCount<2)return;
    if(!t->single && (t->secondCount || t->confirmed))return;
    if(!t->single){t->single=1;t->singleSince=ms;}
    SBPoint a=t->primary;
    if(t->secondCount)a=t->lastSingle;
    else if(near(a,t->anchor,295))a=t->anchor;
    t->lastSingle=a;
    emit(out,0,a);
}

