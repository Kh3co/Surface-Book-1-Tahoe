#include <sys/types.h>
#include <sys/event.h>
#include <sys/stat.h>
#include <sys/proc.h>
#include <sys/wait.h>
#include <sys/sysctl.h>
#include <libproc.h>
#include <unistd.h>
#include <signal.h>
#include <string.h>
#include <stdio.h>
#include <time.h>
#include <fcntl.h>
#include <errno.h>
#include <poll.h>
#include <stdbool.h>

// Only the observed 25B78 pre-login loop. Never change the system's audio settings.
static volatile sig_atomic_t quit;
static void finish(int sig) { (void)sig; quit=1; }
static bool prelogin(void) {
    struct stat st;
    return stat("/dev/console",&st)==0 && st.st_uid==0;
}
typedef struct {pid_t pid; uint64_t birth, cpu, wall; bool stopped;} Sample;
static bool readmx(pid_t p, Sample *v) {
    struct proc_taskallinfo t;
    char path[PROC_PIDPATHINFO_MAXSIZE];
    if(p<=1 || proc_pidinfo(p,PROC_PIDTASKALLINFO,0,&t,sizeof(t))!=sizeof(t) ||
       t.pbsd.pbi_uid!=294 || proc_pidpath(p,path,sizeof(path))<=0 ||
       strcmp(path,"/usr/libexec/audiomxd"))return false;
    *v=(Sample){p,t.pbsd.pbi_start_tvsec*1000000+t.pbsd.pbi_start_tvusec,
        t.ptinfo.pti_total_user+t.ptinfo.pti_total_system,
        clock_gettime_nsec_np(CLOCK_MONOTONIC), t.pbsd.pbi_status==SSTOP};
    return true;
}
static bool same(Sample a, Sample b) {return a.pid==b.pid && a.birth==b.birth;}
static pid_t findmx(void) {
    pid_t list[4096],mx=0;
    int n=proc_listallpids(list,sizeof(list));
    if(n<=0 || n>=4096)return 0;
    bool login=false;
    for(int i=0;i<n;i++){
        char name[128];
        if(proc_name(list[i],name,sizeof(name))<=0)continue;
        if(!strcmp(name,"audioaccessoryd") || !strcasecmp(name,"VoiceOver"))return 0;
        if(!strcmp(name,"loginwindow"))login=true;
        if(!strcmp(name,"audiomxd"))mx=list[i];
    }
    return login?mx:0;
}
static void resume(Sample a) {
    Sample b;
    if(readmx(a.pid,&b)&&same(a,b)&&b.stopped)kill(a.pid,SIGCONT);
}
static void hold(Sample a,int kq) {
    int fd[2];
    if(pipe(fd))return;
    pid_t child=fork();
    if(child<0){close(fd[0]);close(fd[1]);return;}
    if(child==0){
        // The pipe closes if the parent exits unexpectedly. A stalled parent
        // also loses its lease within three seconds.
        close(fd[1]); if(kq>=0)close(kq);
        struct pollfd f={fd[0],POLLIN,0};
        char c;
        while(!quit && poll(&f,1,3000)>0 && read(fd[0],&c,1)==1 && prelogin()){}
        resume(a); _exit(0);
    }
    close(fd[0]);
    Sample b;
    if(!quit && readmx(a.pid,&b) && same(a,b) && !b.stopped &&
       prelogin() && kill(a.pid,SIGSTOP)==0){
        int i=0;
        while(!quit && prelogin() && write(fd[1],"1",1)==1){
            struct timespec timeout={0,400000000};
            struct kevent ev;
            if(kq>=0) {if(kevent(kq,NULL,0,&ev,1,&timeout)<0)break;}
            else nanosleep(&timeout,NULL);
            if(!prelogin() || !readmx(a.pid,&b) || !same(a,b) || !b.stopped)break;
            if(++i%5==0 && findmx()!=a.pid)break;
        }
        resume(a);
    }
    close(fd[1]);
    while(waitpid(child,NULL,0)<0 && errno==EINTR){}
}
int main(int argc,char **argv){
    char os[64];size_t len=sizeof(os);
    if(sysctlbyname("kern.osversion",os,&len,NULL,0) || strcmp(os,"25B78"))return 0;
    if(argc>1){
        if(argc!=3 || strcmp(argv[1],"--check"))return 2;
        Sample s;
        if(!readmx(atoi(argv[2]),&s))return 3;
        printf("prelogin=%d candidate=%d pid=%d cpu_ms=%llu stopped=%d\n",prelogin(),findmx(),s.pid,s.cpu/1000000,s.stopped);
        return 0;
    }
    signal(SIGTERM,finish);signal(SIGINT,finish);signal(SIGHUP,finish);signal(SIGPIPE,SIG_IGN);
    int fd=open("/dev/console",O_EVTONLY), kq=kqueue();
    struct kevent e;
    EV_SET(&e,fd,EVFILT_VNODE,EV_ADD|EV_CLEAR,NOTE_ATTRIB,0,NULL);
    if(kq>=0 && (fd<0 || kevent(kq,&e,1,NULL,0,NULL)<0)){close(kq);kq=-1;}
    Sample prev={0},now;
    int streak=0;
    while(!quit){
        bool idle=prelogin();
        if(idle && readmx(findmx(),&now) && !now.stopped){
            uint64_t dt=now.wall-prev.wall;
            if(same(prev,now) && dt>=2000000000 && dt<6000000000 && now.cpu>prev.cpu &&
               (now.cpu-prev.cpu)*100>dt*45)streak++;
            else streak=0;
            prev=now;
            if(streak>=2){hold(now,kq);prev=(Sample){0};streak=0;}
        }else {prev=(Sample){0};streak=0;}
        if(quit)break;
        struct timespec t={idle?3:45,0};
        if(kq<0)nanosleep(&t,NULL);
        else if(kevent(kq,NULL,0,&e,1,&t)<0 && errno!=EINTR){close(kq);kq=-1;}
    }
    return 0;
}
