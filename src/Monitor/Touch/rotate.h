// SPDX-License-Identifier: GPL-2.0-or-later
#include "map.h"
#include <notify.h>
static unsigned touchMode(uint64_t ms) {
    static int token=-1;
    static uint64_t next,info;
    if(ms>=next) {
        next=ms+24;
        if(token<0 && notify_register_check("local.sb1.BookMonitor.rotation.v1",&token)!=NOTIFY_STATUS_OK){
            token=-1;next=ms+2000;return 0;
        }
        int updated=0;
        if(notify_check(token,&updated)==NOTIFY_STATUS_OK && updated){
            uint64_t v;
            if(!notify_get_state(token,&v))info=v;
        }
    }
    // A stopped app must not be able to leave touches blocked indefinitely.
    uint64_t deadline=info>>12;
    if((info&4)&&deadline>ms&&deadline-ms<=10500)return 4;
    return info&3;
}
static void conditionRotated(TouchState* t,const uint8_t *in,uint64_t ms,uint8_t *clean) {
    static unsigned previous;
    static int release;
    static uint64_t lastFrame;
    unsigned mode=touchMode(ms);
    int fresh=ms-lastFrame>250;
    lastFrame=ms;
    if(mode!=previous||mode==4) {
        memset(t,0,sizeof(*t));
        previous=mode;
        release=1;
    }
    if(mode!=4 && fresh)release=0;
    if(release||mode==4){
        memset(clean,0,52);clean[0]=64;
        if(!in[51])release=0;
        return;
    }
    condition(t,in,ms,clean);
    mapPanel(clean,mode);
}

