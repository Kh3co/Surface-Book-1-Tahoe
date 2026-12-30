#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include <time.h>
#include <stdint.h>
#define AREA "/sb1.book.perf40"
typedef struct {
    double when;
    int ct,gt,cf,gf,cu,gu,ram,rpm,ratl,fanGoal,cpuGoal,gpuCap,managed;
    int fanMode,factory,coreBusy,thermal;
    uint64_t hwp;
} Sample;
typedef struct { unsigned seq; Sample s; } Page;
static double monotime(void){return clock_gettime_nsec_np(CLOCK_MONOTONIC)/1e9;}
static Page *pageOpen(int writer){
    if(writer)shm_unlink(AREA);
    int d=shm_open(AREA,writer?(O_CREAT|O_EXCL|O_RDWR):O_RDONLY,0644);
    if(d<0)return NULL;
    struct stat st;
    Page *p=NULL;
    if((!writer||ftruncate(d,4096)==0)&&fstat(d,&st)==0&&st.st_uid==0&&st.st_size>=4096){
        void *mem=mmap(NULL,4096,writer?PROT_READ|PROT_WRITE:PROT_READ,MAP_SHARED,d,0);
        if(mem!=MAP_FAILED)p=mem;
    }
    close(d);return p;
}
static int getSample(Sample *s){
    Page *p=pageOpen(0);
    if(!p)return 0;
    unsigned a=__atomic_load_n(&p->seq,__ATOMIC_SEQ_CST);
    Sample t=p->s;
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    int ok=a && !(a&1) && a==__atomic_load_n(&p->seq,__ATOMIC_SEQ_CST) && monotime()-t.when<3 && monotime()>=t.when;
    if(ok)*s=t;
    munmap(p,4096);return ok;
}
