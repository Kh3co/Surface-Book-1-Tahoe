    Policy::Work work={};
    IOWorkLoop *loop=nullptr;
    IOTimerEventSource *timer=nullptr;
    bool active=false,qualified=false;
    unsigned ownedGT=0;
    bool setGT(unsigned v) {
        if(!control)return false;
        auto ptr=reinterpret_cast<volatile UInt32 *>(control->getVirtualAddress());
        if(ptr[0x998/4]!=0x00060614)return false;
        volatile UInt32 *limit=ptr+0x994/4;
        unsigned old=*limit;
        if(ownedGT && old!=ownedGT)ownedGT=0;
        if(!ownedGT && old!=255)return v==0;
        unsigned next=v?v:255;
        if(next!=old){*limit=next;ownedGT=v;}
        if(*limit!=next)return false;
        ownedGT=v;
        return true;
    }
    bool endLease(){
        if(!active)return true;
        bool ok=Policy::apply(work,0);
        if(!setGT(0))ok=false;
        active=false;
        for(auto &c:work.cores)if(c.owned)active=true;
        if(ownedGT)active=true;
        if(active && timer && !isInactive())timer->setTimeoutMS(500);
        setProperty("BookClockActive",active);
        return ok && !active;
    }
    static void expiry(OSObject *owner,IOTimerEventSource *src){
        auto self=OSDynamicCast(SB1GTClock,owner);
        if(!self || self->isInactive())return;
        IOLockLock(self->guard);
        self->endLease();
        IOLockUnlock(self->guard);
    }
    IOReturn manage(unsigned arg) {
        unsigned cpu=arg>>8,gt=arg&255;
        if(!arg)return endLease()?kIOReturnSuccess:kIOReturnIOError;
        if(!timer || isInactive() || cpu<8 || cpu>30 || (gt && (gt<6||gt>19)))return kIOReturnBadArgument;
        if(!qualified){
            CPUTrial::Context check={};
            mp_rendezvous_no_intrs(CPUTrial::step,&check);
            for(auto &c:check.cpu)if(!c.ready || !c.hwp)return kIOReturnUnsupported;
            qualified=true;
        }
        uint64_t t=0,p=0;
        if(!CPUTrial::read(0x1a2,t)||((t>>16)&255)!=100||!CPUTrial::read(0x1b1,p)
             ||(p&0x80000015)!=0x80000000 || ((p>>16)&127)>=100 || ((p>>16)&127)<8){
            endLease();return kIOReturnNotReady;
        }
        if(((p>>16)&127)<=15 && cpu>29)cpu=29;
        if(timer->setTimeoutMS(2000)!=kIOReturnSuccess){endLease();return kIOReturnNotReady;}
        bool before=active; active=true;
        if(!Policy::apply(work,cpu)||!setGT(gt)){endLease();return kIOReturnIOError;}
        U64Report report={};
        for(int i=0;i<4;i++){report.v[3*i]=work.cores[i].now;report.v[3*i+1]=work.cores[i].a;report.v[3*i+2]=work.cores[i].m;}
        setProperty("BookCoreSample",&report,sizeof(report));
        if(!before)setProperty("BookClockActive",true);
        return kIOReturnSuccess;
    }
    struct U64Report {uint64_t v[12];};

