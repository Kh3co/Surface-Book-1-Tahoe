#import <Foundation/Foundation.h>
#import <IOKit/IOKitLib.h>
#include <mach/mach.h>
#include <signal.h>
#include <assert.h>
#include "Stats.h"
#include "Policy.h"
static host_t hostPort;
static io_service_t clk,ec,acc;
static volatile sig_atomic_t quit;
static void stop(int x){quit=1;}
static io_service_t lookup(const char *name){return IOServiceGetMatchingService(0,IOServiceMatching(name));}
static id prop(io_service_t d,NSString *key){return d?CFBridgingRelease(IORegistryEntryCreateCFProperty(d,(__bridge CFStringRef)key,NULL,0)):nil;}
static int number(io_service_t d,NSString *key){id n=prop(d,key);return [n isKindOfClass:NSNumber.class]?[n intValue]:-1;}
static int sendValue(io_service_t d,NSString *key,NSNumber *v){
    return d && !IORegistryEntrySetCFProperty(d,(__bridge CFStringRef)key,(__bridge CFTypeRef)v);
}
static int blob(io_service_t d,NSString *key,void *buf,size_t n){
    NSData *data=prop(d,key);
    if(![data isKindOfClass:NSData.class]||data.length!=n)return 0;
    memcpy(buf,data.bytes,n);return 1;
}
static int thermal(Sample *s){
    uint64_t a[9];s->ct=s->ratl=s->cf=-1;
    s->gt=number(clk,@"GTTemperature");
    if(s->gt<=0||s->gt>110)s->gt=-1;
    if(!sendValue(clk,@"SB1ReadThermal",@YES)||!blob(clk,@"SB1ThermalNow",a,sizeof a))return 0;
    if(a[1]!=UINT64_MAX)s->ratl=!!(a[1]&32);
    if(a[6]!=UINT64_MAX)s->cf=100*((a[6]>>8)&255);
    if((a[7]>>31&1)&&a[7]!=UINT64_MAX&&(a[0]>>16&255)==100)s->ct=100-((a[7]>>16)&127);
    return s->ct>0&&s->gt>0&&s->ct<92&&s->gt<92&&!(a[7]&0x15)&&s->ratl>=0;
}
static int fanRead(Sample *s,int *lo,int *hi,int *target){
    uint8_t v[16];
    s->factory=s->fanMode=s->rpm=-1;
    for(int n=0;n<3;n++){
        if(sendValue(ec,@"SB1CheckMode",@YES)&&blob(ec,@"SB1TrialMode",v,16)&&!memcmp(v,"\0\xc9\xa2\x16",4)&&v[4]<2){
            if(!(v[15]&128)){
                s->factory=!v[4];s->fanMode=v[5];s->rpm=v[8]*256+v[9];
                *target=v[6]*256+v[7]; *hi=MIN(9000,v[10]*256+v[11]);*lo=MAX(3500,v[12]*256+v[13]);
                if(s->rpm>13500)s->rpm=-1;
                return s->factory==1&&s->rpm>=0&&*hi>=*lo;
            }
        }
        usleep(30000);
    }
    uint8_t backup[16];
    if(sendValue(ec,@"SB1ReadEC",@YES)&&blob(ec,@"SB1ECBytes",backup,16)){
        int rpm=backup[0]+256*backup[1];
        if(rpm>=0&&rpm<13500)s->rpm=rpm;
    }
    return 0;
}
static int gpuBusy(void){
    if(!acc)acc=lookup("IntelAccelerator");
    NSDictionary *d=prop(acc,@"PerformanceStatistics");
    id u=d[@"Device Utilization % at cur p-state"]?:d[@"Device Utilization %"];
    if(!u||[u intValue]<0||[u intValue]>100)return -1;
    return [u intValue];
}
static int gpuMHz(void){
    int raw=number(clk,@"GTPerformanceStatus");
    int v=(((raw>>17)&511)*50+1)/3;
    return raw==-1||v>1000?-1:v;
}
static void cpuBusy(Sample *s){
    static unsigned prev[4][CPU_STATE_MAX];static int valid;
    processor_info_array_t v=NULL;mach_msg_type_number_t count=0;natural_t n=0;
    s->cu=s->coreBusy=-1;
    if(host_processor_info(hostPort,PROCESSOR_CPU_LOAD_INFO,&n,&v,&count))return;
    if(n==4&&count==4*CPU_STATE_MAX){
        unsigned total=0,busy=0;
        for(unsigned i=0;i<n;i++){
            unsigned sum=0,idle=0;
            for(int j=0;j<CPU_STATE_MAX;j++){
                unsigned x=v[i*CPU_STATE_MAX+j],d=x-prev[i][j];prev[i][j]=x;
                if(j==CPU_STATE_IDLE)idle=d;
                sum+=d;
            }
            total+=sum;busy+=sum-idle;
            if(sum&&valid)s->coreBusy=MAX(s->coreBusy,(int)(100*(sum-idle)/sum));
        }
        if(total&&valid)s->cu=(100*busy+total/2)/total;
        valid=1;
    }
    vm_deallocate(mach_task_self(),(vm_address_t)v,count*sizeof(integer_t));
}
static int memoryUsed(void){
    vm_statistics64_data_t st;mach_msg_type_number_t len=HOST_VM_INFO64_COUNT;
    if(host_statistics64(hostPort,HOST_VM_INFO64,(host_info64_t)&st,&len))return -1;
    double used=(double)st.internal_page_count+st.wire_count+st.compressor_page_count-st.purgeable_count;
    return MIN(100,MAX(0,(int)round(100.*used*vm_kernel_page_size/NSProcessInfo.processInfo.physicalMemory)));
}
static void dump(Sample s){
    printf("CPU %d%% peak=%d%% %dC %dMHz GPU %d%% %dC %dMHz RAM %d%% RATL=%d MFG=%d fan=%d rpm=%d fanGoal=%d cpuGoal=%d gpuMax=%d HWP=%llx managed=%d steps=%d\n",s.cu,s.coreBusy,s.ct,s.cf,s.gu,s.gt,s.gf,s.ram,s.ratl,s.factory,s.fanMode,s.rpm,s.fanGoal,s.cpuGoal,s.gpuCap,s.hwp,s.managed,s.thermal);fflush(stdout);
}
static void tests(void){
    Policy p={};Sample s={};double t=100;
    assert(requestedFan(&p,39,t,3500,7400)==3500);
    assert(requestedFan(&p,60,t,3500,7400)==7329);
    assert(requestedFan(&p,70,t,3500,7400)==7329);
    assert(requestedFan(&p,75,t,3500,7400)==1);
    assert(requestedFan(&p,72,t+1,3500,7400)==1);
    assert(requestedFan(&p,72,t+5,3500,7400)==7400);
    for(int m=-1;m<=1;m++){
        p=(Policy){};s=(Sample){.factory=m};decide(&p,&s,t,54);assert(s.cpuGoal==800&&s.gpuCap==300);
        s.coreBusy=80;decide(&p,&s,t+.2,60);assert(s.cpuGoal==3000&&s.gpuCap==300);
        s.gu=32;decide(&p,&s,t+.4,84);assert(s.cpuGoal==3000&&s.gpuCap==1000);
        decide(&p,&s,t+.6,85);assert(s.cpuGoal==2900&&s.gpuCap==950);
        decide(&p,&s,t+1.2,86);assert(s.cpuGoal==2800&&s.gpuCap==900);
        decide(&p,&s,t+2,82);assert(p.steps==2);
        decide(&p,&s,t+4,81);assert(p.steps==1);
        decide(&p,&s,t+5,80);assert(!p.steps);
    }
    puts("PASS independent load, mode, 85C, recovery and fan curve");
}
int main(int argc,char**argv){@autoreleasepool{
    Sample s={.rpm=-1,.fanMode=-1,.factory=-1};Policy p={};
    if(argc==2&&!strcmp(argv[1],"status")){if(!getSample(&s)){puts("No fresh sample");return 1;}dump(s);return 0;}
    if(argc==2&&!strcmp(argv[1],"test")){tests();return 0;}
    bool daemon=argc==1,observe=argc==2&&!strcmp(argv[1],"observe"),trial=argc==2&&!strcmp(argv[1],"trial");
    bool stockTest=argc==2&&!strcmp(argv[1],"stock-test");
    if(!daemon&&!observe&&!trial&&!stockTest)return 2;
    if(geteuid())return 3;
    signal(SIGTERM,stop);signal(SIGINT,stop);signal(SIGHUP,stop);
    umask(022);
    Page *out=daemon?pageOpen(1):NULL;
    if(daemon&&!out){perror("shared memory");return 4;}
    hostPort=mach_host_self();clk=lookup("SB1GTClock");ec=lookup("SB1ECRead");
    if(!clk)return 5;
    int writable=!observe&&number(clk,@"BookClockVersion")==1;
    int ecReady=!observe&&number(ec,@"BookFanVersion")==2;
    int fanOwned=0,clockOwned=0,fail=0,zero=0,fanFault=0;
    double retry=0,fanTime=0,pubTime=0;
    int maxT=0,gtSum=0,gtCount=0,gtSeen=0,cfMax=0,cuSum=0,cuCount=0,guSum=0,guCount=0;
    uint64_t last[12]={};
    cpuBusy(&s);usleep(200000);
    for(int i=0;!quit&&(daemon||i<30);i++){@autoreleasepool{
        double now=monotime();cpuBusy(&s);s.gu=gpuBusy();
        int valid=thermal(&s),temp=MAX(s.ct,s.gt);
        maxT=MAX(maxT,temp);
        if(s.cu>=0){cuSum+=s.cu;cuCount++;}if(s.gu>=0){guSum+=s.gu;guCount++;}
        s.managed=0;s.hwp=0;
        if(now>=fanTime||(!p.full&&temp>=75&&fanOwned)){
            fanTime=now+0.94;
            int lo=0,hi=0,target=0;
            int canFan=fanRead(&s,&lo,&hi,&target);
            if(s.factory<0)fanTime=now+3;
            if(stockTest){s.factory=0;canFan=0;}
            if(s.rpm>0)zero=0;else if(fanOwned&&s.rpm==0)zero++;
            if(zero>=5)fanFault=1;
            if(s.rpm>1500||s.factory==0)fanFault=0;
            if(ecReady&&canFan&&!fanFault&&valid&&zero<5&&now>=retry){
                int goal=requestedFan(&p,maxT,now,lo,hi);
                int ok=sendValue(ec,@"BookFan",@(goal));
                if(!ok){
                    // Re-read the controller before retrying a single idempotent target.
                    // A failed transaction can change mode or leave an ambiguous reply.
                    usleep(75000);
                    int allowed=fanRead(&s,&lo,&hi,&target);
                    int safe=thermal(&s);
                    if(allowed && safe && (goal==1 || (goal>=lo && goal<=hi && MAX(s.ct,s.gt)<75)))
                        ok=sendValue(ec,@"BookFan",@(goal));
                }
                if(ok){
                    fanOwned=1;s.fanGoal=goal;
                }else {retry=now+3;fail++;s.fanGoal=0;}
            }else s.fanGoal=0;
            if(!s.fanGoal&&fanOwned){
                if(s.factory==1)sendValue(ec,@"BookFan",@0);
                fanOwned=0;zero=0;p.goal=0;p.full=0;
            }
            maxT=0;
        }
        if(fanOwned)s.managed|=2;
        if(writable&&valid&&s.cu>=0&&s.gu>=0&&!fanFault){
            decide(&p,&s,now,temp);
            unsigned arg=(s.cpuGoal/100)*256+(s.gpuCap==1000?0:s.gpuCap/50);
            if(sendValue(clk,@"BookClock",@(arg))){
                clockOwned=1;s.managed|=1;
                uint64_t a[12];
                if(blob(clk,@"BookCoreSample",a,sizeof a)){
                    s.hwp=a[0];
                    for(int k=0;k<12;k+=3)if(last[k+2]&&a[k+2]>last[k+2]&&a[k+1]>=last[k+1]){
                        double mhz=2500.*(a[k+1]-last[k+1])/(a[k+2]-last[k+2]);
                        if(mhz>0&&mhz<3100)cfMax=MAX(cfMax,(int)round(mhz));
                    }
                    memcpy(last,a,sizeof a);
                }
            }else fail++;
        }
        if(!(s.managed&1)){
            if(clockOwned){sendValue(clk,@"BookClock",@0);clockOwned=0;}
            s.cpuGoal=s.gpuCap=0;memset(last,0,sizeof last);
        }
        for(int k=0;k<4&&!quit;k++){
            int v=gpuMHz();if(v>=0)gtSeen++;if(v>0){gtSum+=v;gtCount++;}
            int us=(int)((now+.05*(k+1)-monotime())*1e6);
            if(us>0&&us<=200000)usleep(us);
        }
        if(now>=pubTime){
            pubTime=now+.92;s.when=monotime();s.ram=memoryUsed();
            s.gf=gtCount?(gtSum+gtCount/2)/gtCount:gtSeen?0:-1;
            if(cfMax)s.cf=cfMax;
            if(cuCount)s.cu=(cuSum+cuCount/2)/cuCount;
            if(guCount)s.gu=(guSum+guCount/2)/guCount;
            gtSeen=gtSum=gtCount=cfMax=cuSum=cuCount=guSum=guCount=0;
            if(out){
                __atomic_add_fetch(&out->seq,1,__ATOMIC_SEQ_CST);
                out->s=s;
                __atomic_add_fetch(&out->seq,1,__ATOMIC_SEQ_CST);
            }else dump(s);
        }
    }}
    if(clockOwned)sendValue(clk,@"BookClock",@0);
    if(fanOwned&&s.factory==1)sendValue(ec,@"BookFan",@0);
    if(out){munmap(out,4096);shm_unlink(AREA);}
    if(!daemon)printf("write errors=%d\n",fail);
    return 0;
}}
