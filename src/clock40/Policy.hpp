// 6300U only. HWP limits are a temporary lease. Respect concurrent OS changes.
namespace Policy {
using namespace CPUTrial;
struct Core { U saved,owned,now,cap,a,m; unsigned ok; };
struct Work { Core cores[4]; unsigned target; };
static void run(void *p) {
    Work &w=*static_cast<Work*>(p);
    unsigned n=cpu_number();if(n>=4)return;
    Core &s=w.cores[n]; s.ok=0;
    U old=0;
    if(!read(0x774,old))return;
    if(s.owned && old!=s.owned)s.owned=0;
    U base=s.owned?s.saved:old;
    U next=base;
    if(w.target){
        if((base&(1ULL<<42)) || !read(0x771,s.cap))return;
        unsigned max=ratio(base),min=base&255;
        if(max>(s.cap&255))max=s.cap&255;
        if(max>30)max=30;
        unsigned v=w.target>max?max:w.target;
        if(v<min)v=min;
        if(v<((s.cap>>24)&255) || v>max || v<8 || v>30)return;
        next=(base&~0xffffffULL)|(U(v)*0x10101ULL);
    }
    if(next!=old){
        if(wrmsr_carefully(0x774,next))return;
        s.saved=base;s.owned=next==base?0:next;
        if(!read(0x774,old) || old!=next)return;
    }
    if(!w.target)s.owned=0;
    s.now=old;
    if(!read(0xe8,s.a)||!read(0xe7,s.m))return;
    s.ok=1;
}
static bool apply(Work& w,unsigned target){
    w.target=target;
    for(auto &c:w.cores)c.ok=0;
    mp_rendezvous_no_intrs(run,&w);
    for(auto &c:w.cores)if(!c.ok)return false;
    return true;
}
}
