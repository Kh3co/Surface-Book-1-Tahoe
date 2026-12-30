#include <stdint.h>
#include <assert.h>
#include <stdio.h>
static int busy=1, calls, failUnlock, failReceive, failLock, reconnect;
static int IOConnectCallScalarMethod(uint32_t c,uint32_t s,const uint64_t*in,uint32_t n,uint64_t*out,uint32_t*m){
    assert(c==8);
    if(s==3){
        assert(in && n==1 && !out && !m);
        if(!*in&&failUnlock)return 11;
        if(*in&&failLock)return 12;
        busy=*in!=0;return 0;
    }
    assert(s==1 && !in && !n && out && m);
    assert(!busy); ++calls;
    if(failReceive)return 13;
    *out=reconnect?UINT64_MAX:9000;
    return 0;
}
#include "input_gate.h"
static int recvFrame(SBInputGate*g) {
    uint64_t len=0;uint32_t num=1;
    return gateScalar(g,8,1,0,0,&len,&num);
}
static int toggle(SBInputGate*g,uint64_t on){
    return gateScalar(g,8,3,&on,1,0,0);
}
int main(void) {
    SBInputGate g={.fresh=1};
    assert(!recvFrame(&g)&&busy);
    assert(!toggle(&g,1)&&busy);
    assert(!toggle(&g,0)&&!busy);
    assert(!recvFrame(&g)&&busy);
    // Parser throws before process_end; then falls straight into receive.
    assert(!recvFrame(&g)&&busy&&g.recovered==1);
    assert(!toggle(&g,0)&&!busy);
    assert(!recvFrame(&g)&&busy);
    failUnlock=1;int count=calls;
    assert(recvFrame(&g)==11&&busy&&calls==count);
    failUnlock=0;failReceive=1;assert(recvFrame(&g)==13&&!busy);
    failReceive=0;failLock=1;assert(recvFrame(&g)==12&&!busy);
    failLock=0;reconnect=1;assert(!recvFrame(&g)&&!busy);
    reconnect=0;
    for(unsigned i=0;i<100000;i++){
        assert(!recvFrame(&g)&&busy);
        if(i%3!=0)assert(!toggle(&g,0)&&!busy);
    }
    assert(g.recovered==33334);
    assert(!toggle(&g,0));
    uint8_t msg[9000]={0};msg[8]=0xee;msg[3]=143;
    int before=calls;uint32_t m=1;uint64_t len=0;
    assert(!readStable(&g,8,1,0,0,&len,&m,msg,sizeof(msg)));
    assert(calls==before+2 && busy && len==9000);
    assert(!toggle(&g,0));
    msg[3]=8997&255;msg[4]=8997>>8;
    assert(!readStable(&g,8,1,0,0,&len,&m,msg,sizeof(msg)));
    assert(calls==before+3 && busy && len==9000);
    assert(!changedFrame(0,9000,146) && !changedFrame(msg,5,7));
    puts("PASS mismatched EDS1 length bounded retry and matching header");
    puts("PASS 100000 frames, skipped end/begin, stale connection, lock, receive and reconnect errors");
}
