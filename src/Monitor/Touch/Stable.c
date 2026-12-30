// SPDX-License-Identifier: GPL-2.0-or-later
#include <IOKit/IOKitLib.h>
#include <time.h>
#include "condition.h"
#include "input_gate.h"
#include <stdio.h>
#include "rotate.h"
static SBInputGate gate;
static const uint8_t *mapped;
static uint64_t capacity;
static TouchState state;
const mach_port_t kIOMasterPortDefault=MACH_PORT_NULL;
CFMutableDictionaryRef SBServiceMatching(const char *n) {return IOServiceMatching(n);}
kern_return_t SBServiceGetMatchingServices(mach_port_t p,CFDictionaryRef d,io_iterator_t *it) {
    return IOServiceGetMatchingServices(p,d,it);
}
io_object_t SBIteratorNext(io_iterator_t it){return IOIteratorNext(it);}
kern_return_t SBObjectRelease(io_object_t o){return IOObjectRelease(o);}
kern_return_t SBServiceOpen(io_service_t b,task_port_t p,uint32_t t,io_connect_t *c) {
    state=(TouchState){0};
    gate=(SBInputGate){.fresh=1};
    return IOServiceOpen(b,p,t,c);
}
kern_return_t SBServiceClose(io_connect_t c){
    if(gate.held)gateSet(&gate,c,0);
    return IOServiceClose(c);
}
kern_return_t SBConnectMapMemory(io_connect_t c,uint32_t t,task_port_t p,
        mach_vm_address_t *a,mach_vm_size_t *n,IOOptionBits opts) {
    int rc=IOConnectMapMemory(c,t,p,a,n,opts);
    if(!rc && !t && a && n){mapped=(const uint8_t *)(uintptr_t)*a;capacity=*n;}
    return rc;
}
kern_return_t SBConnectUnmapMemory(io_connect_t c,uint32_t t,task_port_t p,mach_vm_address_t a) {
    mapped=0;capacity=0;
    return IOConnectUnmapMemory(c,t,p,a);
}
kern_return_t SBConnectCallScalarMethod(mach_port_t c,uint32_t sel,const uint64_t *in,uint32_t n,
        uint64_t *out,uint32_t *m) {
    unsigned before=gate.recovered;
    int rc=readStable(&gate,c,sel,in,n,out,m,mapped,capacity);
    if(before!=gate.recovered && before<4)
        fprintf(stderr,"SB1 resumed input after unfinished frame (%u)\n",gate.recovered);
    return rc;
}
kern_return_t SBConnectCallStructMethod(mach_port_t c,uint32_t sel,const void *in,size_t n,
        void *out,size_t *m) {
    uint8_t clean[52];
    if(sel==2 && n==sizeof(clean) && in && *(const uint8_t *)in==64){
        conditionRotated(&state,in,clock_gettime_nsec_np(CLOCK_MONOTONIC)/1000000,clean);
        in=clean;
    }
    return IOConnectCallStructMethod(c,sel,in,n,out,m);
}


