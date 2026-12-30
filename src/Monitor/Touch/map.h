// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <stdint.h>
#include <string.h>
// Map normalized physical coordinates into the logical screen, after the
// existing physical-coordinate jitter and gesture filters have run.
static inline void mapPanel(uint8_t *r, unsigned q) {
    if(!q || r[0]!=64)return;
    for(unsigned i=0;i<r[51]&&i<10;i++){
        uint8_t *a=r+1+5*i;
        if(!(a[0]&1))continue;
        int x=a[1]+(a[2]<<8),y=a[3]+(a[4]<<8);
        if(x>32767||y>32767)continue;
        int u=x,v=y;
        if(q==1){u=32767-y;v=x;}
        if(q==2){u=32767-x;v=32767-y;}
        if(q==3){u=y;v=32767-x;}
        a[1]=u;a[2]=u>>8;a[3]=v;a[4]=v>>8;
    }
}
