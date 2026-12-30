#include "condition.h"
#include <assert.h>
#include <stdio.h>

static SBPoint point(const uint8_t *out,int i) {
    const uint8_t *s=out+1+5*i;
    assert(s[0]==1+2*i);
    SBPoint p={s[1]+(s[2]<<8),s[3]+(s[4]<<8)};
    assert(p.x<=32767 && p.y<=32767);
    return p;
}

static void twoFinger(void) {
    uint8_t out[52],in[52]={64};TouchState t={0};
    // Both land together, pause past the HID long-press timer, then lift
    // separately. Neither a single nor a native two-finger tap is emitted.
    for(int i=0;i<112;i++) {
        in[51]=0;
        if(i<111)emit(in,0,(SBPoint){11000,13000+i%7});
        if(i<100)emit(in,1,(SBPoint){12000+i%12,13000});
        condition(&t,in,i*10,out);
        assert(!out[51]);
    }
    // A short initial stagger must not keep emitting a single for 650ms.
    for(int i=0;i<90;i++) {
        in[51]=0;
        emit(in,0,(SBPoint){11000,13000});
        if(i>=6)emit(in,1,(SBPoint){14000,13000});
        condition(&t,in,1200+i*10,out);
        if(i>=50)assert(out[51]==2);
    }
    in[51]=0;condition(&t,in,2100,out);assert(!out[51]);
    // A stable edge echo in the same column must not become a second finger.
    for(int i=0;i<95;i++) {
        emit(in,0,(SBPoint){13500+i*25,12500});
        emit(in,1,(SBPoint){13500+i*25,32000});
        condition(&t,in,2200+i*10,out);
        assert(out[51]==(i!=0));
    }
    in[51]=0;condition(&t,in,3150,out);assert(!out[51]);
    // Close parallel contacts, alternating report order and jitter, merged
    // for 50 ms. The entire span stays constant until final release.
    int spacing=0;
    for(int i=0;i<60;i++) {
        in[51]=0;
        SBPoint a={11500-i%3*12,13000-i*82};
        SBPoint b={12500+i%5*17,13000-i*82};
        if(i>=20 && i<25)emit(in,0,b);
        else {emit(in,0,i%2?b:a);emit(in,1,i%2?a:b);}
        condition(&t,in,3200+i*10,out);
        if(i<4)continue;
        assert(t.mode==SB_PAN && out[51]==2);
        SBPoint l=point(out,0),r=point(out,1);
        if(i==4)spacing=r.x-l.x;
        assert(spacing>=2199 && r.x-l.x==spacing && l.y==r.y);
        int k=i==20?19:i>=25?i-2:i>=21?i-1:i;
        assert(l.y==13000-k*82);
    }
    // A long loss ends just once. A stationary new pair must not tap.
    for(int i=0;i<20;i++) {
        in[51]=0;emit(in,0,(SBPoint){11500,8162});
        if(i>14)emit(in,1,(SBPoint){12500,8162});
        condition(&t,in,3800+i*10,out);
        assert(out[51]==(i<13?2:0));
    }
    in[51]=0;condition(&t,in,4000,out);assert(!out[51]);
    for(int s=-1;s<=1;s+=2) {
        for(int i=0;i<28;i++) {
            SBPoint a={11000-s*i*54,16000}, b={15000+s*i*54,16000};
            emit(in,0,a);emit(in,1,b);
            condition(&t,in,5000+s*500+i*10,out);
            if(i<4)continue;
            assert(t.mode==SB_PINCH && out[51]==2);
            assert(point(out,0).x==a.x && point(out,1).x==b.x);
        }
        in[51]=0;condition(&t,in,5300+s*500,out);assert(!out[51]);
    }
    puts("PASS stationary pairs, staggered landing, edge echoes, close fingers, ID swaps, short merges, long release and both pinch directions");
}
static void recoverPair(void) {
    uint8_t out[52],in[52]={64};TouchState t={0};
    for(int i=0;i<=10;i++) {
        emit(in,0,(SBPoint){11000,17000-i*100});
        emit(in,1,(SBPoint){14000,17000-i*100});
        condition(&t,in,10*i,out);
    }
    assert(out[51]==2 && point(out,0).y==16000);
    const int times[]={7,68,107,137,252};
    for(int i=0;i<5;i++) {
        int y=16000-10*times[i];
        emit(in,0,(SBPoint){11000,y});
        if(i==2 || i==4)emit(in,1,(SBPoint){14000,y});
        condition(&t,in,100+times[i],out);
        if(i<4)assert(out[51]==2 && point(out,0).y==16000);
        else assert(!out[51]);
    }
    for(int i=1;i<=100;i++) {
        emit(in,0,(SBPoint){11000,13480-50*i});
        emit(in,1,(SBPoint){14000,13480-50*i});
        condition(&t,in,352+10*i,out);
        assert(out[51]!=1);
        if(i>=6)assert(out[51]==2 && point(out,0).y==13480-50*i);
    }
    for(int i=1;i<=85;i++) {
        emit(in,0,(SBPoint){11000,8480-i*10});
        condition(&t,in,1352+10*i,out);
        assert(out[51]==(i<=13?2:0));
    }
    // One finger remains down after the timeout, then the pair moves again.
    for(int i=0;i<20;i++) {
        emit(in,0,(SBPoint){11000,7630+80*i});
        emit(in,1,(SBPoint){14000,7630+80*i});
        condition(&t,in,2212+10*i,out);
        assert(out[51]!=1);
        if(i>=4)assert(out[51]==2);
    }
    // Several recoveries within 130 ms, preserving only post-gap motion.
    int y=9150;
    for(int i=0;i<3;i++) {
        int ms=2402+140*i;
        emit(in,0,(SBPoint){11000,y-900});
        condition(&t,in,ms+70,out);
        y-=1600;
        emit(in,0,(SBPoint){11000,y});
        emit(in,1,(SBPoint){14000,y});
        condition(&t,in,ms+130,out);
        assert(out[51]==2 && point(out,0).y==9150-i*100);
        y-=100;
        emit(in,0,(SBPoint){11000,y});
        emit(in,1,(SBPoint){14000,y});
        condition(&t,in,ms+140,out);
        assert(out[51]==2 && point(out,0).y==9050-i*100);
    }
    puts("PASS 7/68/107/137/252 ms replay, single-finger quarantine, pair re-entry and repeated 130 ms rebasing");
}
static void bridgeTest(void){
    uint8_t in[52]={64},out[52];TouchState t={0};
    for(int k=0;k<=10;k++){
        emit(in,0,(SBPoint){11000,11000+k*100});
        emit(in,1,(SBPoint){14100,11000+k*100});
        condition(&t,in,k*10,out);
    }
    for(int k=1;k<=12;k++){
        emit(in,0,(SBPoint){14100,12000+k*80});
        condition(&t,in,100+k*10,out);
        assert(out[51]==2&&point(out,0).y==12000+(k-1)*80);
        assert(point(out,1).x-point(out,0).x==3100);
    }
    for(int k=0;k<=4;k++){
        emit(in,0,(SBPoint){11000,13900+k*80});
        emit(in,1,(SBPoint){14100,13900+k*80});
        condition(&t,in,230+k*10,out);
        assert(out[51]==2&&point(out,0).y==12880+k*80);
    }
    puts("PASS bounded single contact in pan, no distance replay on return");
}
int main(){
    bridgeTest();
    recoverPair();
    twoFinger();
    uint8_t out[52],in[52]={64};TouchState t={0};
    for(int i=0;i<103;i++){
        in[51]=0;emit(in,0,(SBPoint){19311,12586});
        if(i%7<3)emit(in,1,(SBPoint){19122,i%2?32085:682});
        condition(&t,in,i*10,out);
        assert(out[51]==(i!=0));
    }
    in[51]=0;condition(&t,in,1040,out);assert(!out[51]);
    for(int i=0;i<65;i++){
        in[51]=0;
        emit(in,0,(SBPoint){11000-i*13,13000+i*55});
        emit(in,1,(SBPoint){15000+i*13,13000+i*55});
        condition(&t,in,1800+i*10,out);
        if(i>=4)assert(out[51]==2);
    }
    in[51]=0;condition(&t,in,2450,out);assert(!out[51]);
    for(int i=0;i<2;i++){
        emit(in,0,(SBPoint){12000,8500});condition(&t,in,2500+i*10,out);
        assert(out[51]==i);
    }
    in[51]=0;condition(&t,in,2530,out);assert(!out[51]);
    puts("PASS single tap, stationary contacts, short-lived false touches, scrolling and pinch tracks, release");
}
