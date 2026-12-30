// SKU-specific, bounded CPU clock experiment. No persistent mode, no raw MSR API.
extern "C" {
    int cpu_number(void);
    void mp_rendezvous_no_intrs(void (*)(void *),void *);
    int rdmsr64_carefully(uint32_t,uint64_t *);
    int wrmsr_carefully(uint32_t,uint64_t);
}
namespace CPUTrial {
using U=uint64_t;
struct State {
    U ready,hwp,base,turbo,initial,capability,before,limited,after,writes,overrides,fault,finalRequest;
    U rawBefore,rawLimited,rawAfter;
    U a,m,restore,applied;
    U turboDisabled,perfControl,tdpSelect,turboAct,limit0,limit1,limit2,liveReasons,pkgLimits,thermStatus;
};
enum Phase { Init, Baseline, Limit, Refresh, Restore, Finish };
struct Context { State cpu[4]; Phase phase; unsigned target; bool fixed; };
static bool read(unsigned addr,U& out){return rdmsr64_carefully(addr,&out)==0;}
static unsigned char ratio(U v){return (v>>8)&255;}
static void step(void *opaque) {
    Context &ctx=*static_cast<Context*>(opaque);
    unsigned i=cpu_number(); if(i>=4)return;
    auto &s=ctx.cpu[i];
    if(ctx.phase==Init) {
        unsigned ax,bx,cx,dx;
        asm volatile("cpuid":"=a"(ax),"=b"(bx),"=c"(cx),"=d"(dx):"a"(1),"c"(0));
        if ((ax&0xfffffff0)!=0x406e0 || (cx&(1U<<31)) || !(cx&(1U<<7)))return;
        asm volatile("cpuid":"=a"(ax),"=b"(bx),"=c"(cx),"=d"(dx):"a"(6),"c"(0));
        if(!(cx&1))return;
        U info=0,enabled=0;
        if(!read(0xce,info)||!read(0x1ad,s.turbo))return;
        s.base=ratio(info);
        if((s.base!=24 && s.base!=25) || (s.turbo&65535)!=0x1d1e)return;
        if((ax&128) && !read(0x770,enabled))return;
        s.hwp=enabled&1;
        if(s.hwp && !read(0x771,s.capability))return;
        if(!read(s.hwp?0x774:0x199,s.initial))return;
        U misc=0;
        s.turboDisabled=read(0x1a0,misc)?((misc>>38)&1):2;
        read(0x199,s.perfControl);
        read(0x64b,s.tdpSelect);
        read(0x64c,s.turboAct);
        read(0x610,s.pkgLimits);
        read(0x64f,s.limit0);
        if(!s.hwp)return;
        if(s.hwp && ((s.initial&(1ULL<<42)) || (s.capability&255)<29))return;
        s.ready=1; return;
    }
    if(!s.ready)return;
    const unsigned request=s.hwp?0x774:0x199;
    U old=0;
    if(!read(request,old)){s.fault=1;return;}
    U why=0,therm=0;
    read(0x64f,why);
    if(ctx.phase==Limit)s.limit0=why;
    if(ctx.phase==Refresh || ctx.phase==Restore) {
        s.liveReasons|=why&0xffff;
        if(read(0x19c,therm))s.thermStatus|=therm&0x5555;
    }
    if(ctx.phase==Restore)s.limit1=why;
    if(ctx.phase==Finish)s.limit2=why;
    if(ctx.phase!=Refresh) {
        U a=0,m=0,status=0;
        if(!read(0xe8,a)||!read(0xe7,m)||!read(0x198,status))s.fault=2;
        U mhz=(m>s.m && a>=s.a && a-s.a<1000000000000ULL)?
            (a-s.a)*s.base*100/(m-s.m):0;
        if(ctx.phase==Limit){s.before=mhz;s.rawBefore=ratio(status);}
        if(ctx.phase==Restore){s.limited=mhz;s.rawLimited=ratio(status);}
        if(ctx.phase==Finish){s.after=mhz;s.rawAfter=ratio(status);s.finalRequest=old;}
        s.a=a;s.m=m;
    }
    if(ctx.phase==Restore) {
        // If another owner has changed any bits, defer to it.
        if(s.writes && old==s.applied && wrmsr_carefully(request,s.restore))s.fault=4;
        return;
    }
    if((ctx.phase!=Limit && ctx.phase!=Refresh) || !ctx.target || s.fault)return;
    if(old==s.applied && s.writes)return;
    if(s.writes)s.overrides++;
    if(ratio(old)<ctx.target || (!ctx.fixed && ratio(old)==ctx.target))return;
    U updated=(old & ~0xff00ULL) | (U(ctx.target)<<8);
    if(s.hwp) {
        if(old&(1ULL<<42))return;
        if(ctx.target<((s.capability>>24)&255))return;
        if((old&255)>ctx.target)updated=(updated&~255ULL)|ctx.target;
        if(((old>>16)&255)>ctx.target)updated=(updated&~0xff0000ULL)|(U(ctx.target)<<16);
        // Keep the operating system's EPP and never exceed its upper bound.
        if(ctx.fixed) {
            if((s.capability&255)<ctx.target || ((old>>16)&255)<ctx.target)return;
            updated=(updated&~0xffffffULL)|(U(ctx.target)*0x10101);
        }
    } else if(ratio(old)>30 && ratio(old)!=255)return;
    if(updated==old)return;
    if(wrmsr_carefully(request,updated)) {s.fault=3;return;}
    s.restore=old;s.applied=updated;s.writes++;
}
static IOReturn runTrial(IOService *service,unsigned target,bool fixed) {
    Context ctx={};ctx.target=target;ctx.fixed=fixed;
    auto call=[&](Phase phase){ctx.phase=phase;mp_rendezvous_no_intrs(step,&ctx);};
    call(Init);
    bool ok=true;
    for(auto &s:ctx.cpu) if(!s.ready)ok=false;
    if(ok && target) {
        call(Baseline);IOSleep(1100);
        call(Limit);
        for(int i=0;i<625 && !service->isInactive();++i) {
            IOSleep(8);
            if(i<624)call(Refresh);
            bool abort=false;
            for(auto &s:ctx.cpu)if(s.fault || (s.thermStatus&0x15))abort=true;
            if(abort)break;
        }
        call(Restore);IOSleep(1250);call(Finish);
    }
    for(auto &s:ctx.cpu)if(s.fault)ok=false;
    service->setProperty("CPUTrialReport",&ctx.cpu[0],sizeof(ctx.cpu));
    return ok?kIOReturnSuccess:kIOReturnNotReady;
}
}
