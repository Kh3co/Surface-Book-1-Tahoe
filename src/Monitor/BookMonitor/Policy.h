#include <math.h>
typedef struct {
    double cpuUntil,gpuUntil,fullSince,recover,nextStep;
    int full,steps,goal;
} Policy;
static int requestedFan(Policy *p,int t,double now,int lo,int hi){
    if(t>=75){ p->full=1;p->fullSince=0; }
    if(p->full){
        if(t>72)p->fullSince=0;
        else if(!p->fullSince)p->fullSince=now;
        else if(now-p->fullSince>=3)p->full=0;
        if(p->full)return p->goal=1;
    }
    int n=(int)lround(3500+(t-40)*6700./35);
    if(n>hi)n=hi;
    if(n<lo)n=lo;
    if(p->goal<lo||p->goal>hi||abs(p->goal-n)>=150)p->goal=n;
    return p->goal;
}
static void decide(Policy *p,Sample *s,double now,int temp){
    if(s->coreBusy>=24 || s->cu>=10)p->cpuUntil=now+1.5;
    if(s->gu>=3)p->gpuUntil=now+1.5;
    if(temp>=85){
        p->recover=0;
        if(now>=p->nextStep){if(p->steps<22)p->steps++;p->nextStep=now+.5;}
    }else if(temp<=82 && p->steps){
        if(!p->recover)p->recover=now+2;
        if(now>=p->recover && now>=p->nextStep){p->steps--;p->nextStep=now+.5;}
    }else p->recover=0;
    s->thermal=p->steps;
    s->cpuGoal=now<p->cpuUntil?3000-100*p->steps:800;
    int gt=1000-50*p->steps;
    s->gpuCap=now<p->gpuUntil?(gt<300?300:gt):300;
}
