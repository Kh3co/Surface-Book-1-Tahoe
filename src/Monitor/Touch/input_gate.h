// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <stdint.h>
// Single reader, one connection per instance of the pinned v1.4 daemon.
// The ABI is defined in IPTSKenerlUserShared.h. The parser's exception
// path may retry ReceiveInput without ever sending ToggleProcessing(0).
// Never block inside receive while preventing the kernel from producing.
enum { SB_RECEIVE=1, SB_PROCESSING=3 };
typedef struct { int held, fresh; unsigned recovered; } SBInputGate;
static int gateSet(SBInputGate *g, uint32_t c, uint64_t on) {
    int rc=IOConnectCallScalarMethod(c,SB_PROCESSING,&on,1,0,0);
    if(!rc){g->held=(on!=0);g->fresh=0;}
    return rc;
}
static int gateScalar(SBInputGate *g, uint32_t c, uint32_t sel, const uint64_t *in,
                      uint32_t n, uint64_t *out, uint32_t *m) {
    if(sel==SB_PROCESSING && in && n==1 && !out && !m){
        if(!g->fresh && g->held==(*in!=0))return 0;
        return gateSet(g,c,*in);
    }
    if(sel!=SB_RECEIVE || n || !out || !m || *m!=1)
        return IOConnectCallScalarMethod(c,sel,in,n,out,m);
    int retry=g->held;
    if(g->fresh || g->held) {
        int rc=gateSet(g,c,0);
        if(rc)return rc;
    }
    int rc=IOConnectCallScalarMethod(c,sel,in,n,out,m);
    if(rc || !*m || *out==UINT64_MAX)return rc;
    // Acquire here too: after an exception Device::processing can still
    // be true, in which case Device::process_begin skips its scalar call.
    rc=gateSet(g,c,1);
    if(!rc && retry)g->recovered++;
    return rc;
}


// Test25 places its synthetic EDS1 report after a three-byte prefix.
// Receive and ToggleProcessing are separate calls. If another frame
// landed in between, never combine its header with the previous length.
static int changedFrame(const uint8_t *map,uint64_t capacity,uint64_t len) {
    if(!map || len==UINT64_MAX || len<10 || len>capacity || map[8]!=0xee)return 0;
    uint32_t size=(uint32_t)map[3] | (uint32_t)map[4]<<8 |
        (uint32_t)map[5]<<16 | (uint32_t)map[6]<<24;
    return size>=7 && size!=len-3;
}
static int readStable(SBInputGate *g,uint32_t c,uint32_t sel,const uint64_t *in,
                      uint32_t n,uint64_t *out,uint32_t *m,const uint8_t *map,uint64_t cap) {
    int rc=gateScalar(g,c,sel,in,n,out,m);
    if(rc || sel!=SB_RECEIVE || n || !out || !m || *m!=1 || !g->held)return rc;
    // The newer frame is pending. Retry once only; do not enlarge the reader's span.
    if(!changedFrame(map,cap,*out))return rc;
    rc=gateSet(g,c,0);
    if(rc)return rc;
    return gateScalar(g,c,sel,in,n,out,m);
}
