// Surface Book 1: apply a fractional gain only to phased continuous scroll.
// Does not tap keystrokes, pointer motion, clicks, or magnification gestures.
#import <AppKit/AppKit.h>
#import <ApplicationServices/ApplicationServices.h>
#include <IOKit/IOKitLib.h>
#include <math.h>
#include <time.h>
static CFMachPortRef port;
static io_service_t panel;
static int multi=-1,screen,observed;
static double gain,padScale=.09,screenScale=.042;
static int axisMode=1; // 1 = two-axis pixel deltas, 0 = preserve the original phases
static double rem[2][2];
static uint64_t previous;
static int debug;
static int readCount(void){
    if(!panel)panel=IOServiceGetMatchingService(kIOMasterPortDefault,IOServiceMatching("SurfaceTouchscreenHIDEventDriver"));
    if(!panel)return -1;
    CFTypeRef v=IORegistryEntryCreateCFProperty(panel,CFSTR("SB1Multi"),kCFAllocatorDefault,0);
    int n=0;
    if(v){
        if(CFGetTypeID(v)==CFNumberGetTypeID())CFNumberGetValue((CFNumberRef)v,kCFNumberIntType,&n);
        CFRelease(v);
    }
    return n;
}
static uint64_t noticed;
static int seenCount;
static void updatePanel(CFRunLoopTimerRef ref,void *data){
    int n=readCount();
    if(n!=seenCount){
        seenCount=n;noticed=clock_gettime_nsec_np(CLOCK_MONOTONIC)/1000000;
    }
}
static int scaled(int axis,int which,double raw){
    double d=gain*raw+rem[axis][which];
    int delta=(int)round(d);
    rem[axis][which]=d-delta;
    int cap=which?2:24;
    return delta>cap?cap:delta < -cap?-cap:delta;
}
static CGEventRef filter(CGEventTapProxy proxy,CGEventType type,CGEventRef event,void *info){
    if(type==kCGEventTapDisabledByTimeout || type==kCGEventTapDisabledByUserInput){
        if(port)CGEventTapEnable(port,true);
        return event;
    }
    if(type!=kCGEventScrollWheel||!event)return event;
    #define FIELD(f) CGEventGetIntegerValueField(event,f)
    int continuous=FIELD(kCGScrollWheelEventIsContinuous);
    int phase=FIELD(kCGScrollWheelEventScrollPhase);
    int inertia=FIELD(kCGScrollWheelEventMomentumPhase);
    int y=FIELD(kCGScrollWheelEventPointDeltaAxis1);
    if(debug && observed++<6)printf("event %d %d %d %d\n",continuous,phase,inertia,y);
    // SB1 reports trackpad phases but fails to set IsContinuous.
    // Leave detented wheels and already-precise external devices alone.
    if(continuous || (!phase && !inertia))return event;
    uint64_t now=clock_gettime_nsec_np(CLOCK_MONOTONIC)/1000000;
    if(!previous||(!inertia&&((phase&1)||now-previous>280))){
        int n=readCount();
        screen=(n>=0 && n!=multi && (n!=seenCount || now-noticed<850));
        multi=n;
        gain=screen?screenScale:padScale;
        memset(rem,0,sizeof(rem));
    }
    previous=now;
    int original=FIELD(kCGScrollWheelEventDeltaAxis1);
    double originalFixed=CGEventGetDoubleValueField(event,kCGScrollWheelEventFixedPtDeltaAxis1);
    CGEventSetIntegerValueField(event,kCGScrollWheelEventIsContinuous,1);
    for(int axis=0;axis<2;axis++){
        CGEventField p=kCGScrollWheelEventPointDeltaAxis1+axis,l=kCGScrollWheelEventDeltaAxis1+axis,f=kCGScrollWheelEventFixedPtDeltaAxis1+axis;
        int pt=scaled(axis,0,FIELD(p)),line=scaled(axis,1,FIELD(l));
        double fix=(double)pt/10;
        CGEventSetIntegerValueField(event,l,line);
        CGEventSetDoubleValueField(event,f,fmax(-2.4,fmin(2.4,fix)));
        CGEventSetIntegerValueField(event,p,pt);
    }
    // The phase marks the start of predominant-axis selection in some
    // scroll views. Pixel deltas need no axis choice. Preserve both
    // components on the same event, including any momentum deltas.
    if (axisMode==1) {
        CGEventSetIntegerValueField(event,kCGScrollWheelEventScrollPhase,0);
        CGEventSetIntegerValueField(event,kCGScrollWheelEventMomentumPhase,0);
        CGEventSetIntegerValueField(event,kCGScrollWheelEventScrollCount,0);
    }
    if(debug && observed<=3000)printf("%llu %d %d %d %d %d\n",now,screen,phase,inertia,y,(int)FIELD(kCGScrollWheelEventPointDeltaAxis1));
    if(debug && observed<=100)printf("detail %d %.4f %lld %lld\n",original,originalFixed,FIELD(kCGScrollWheelEventDeltaAxis1),FIELD(kCGScrollWheelEventIsContinuous));
    return event;
}
int main(int argc,char**argv){
 @autoreleasepool{
    setvbuf(stdout,NULL,_IOLBF,0);
    [NSApplication sharedApplication];
    [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
    BOOL ask=argc>1&&!strcmp(argv[1],"--ask");
    NSString *dir=[NSHomeDirectory() stringByAppendingString:@"/Library/Application Support/BookScroll"];
    NSString *conf=[dir stringByAppendingString:@"/gain.txt"];
    FILE *f=fopen(conf.fileSystemRepresentation,"r");
    if(f){
        double a=0,b=0;
        if(fscanf(f,"%lf%lf",&a,&b)==2 && a>=0.001 && a<=1 && b>=0.001 && b<=1){screenScale=a;padScale=b;}
        int mode;
        if(fscanf(f,"%d",&mode)==1 && (mode==0 || mode==1))axisMode=mode;
        fclose(f);
    }
    if(ask){
        NSDictionary *opts=@{(__bridge NSString*)kAXTrustedCheckOptionPrompt:@YES};
        AXIsProcessTrustedWithOptions((__bridge CFDictionaryRef)opts);
        return 0;
    }
    debug=argc>1&&!strcmp(argv[1],"--measure");
    printf("BookScroll 1.1 screen %.5f pad %.5f twoAxis %d trusted %d\n",screenScale,padScale,axisMode,AXIsProcessTrusted());
    for(int i=0;!port;i++){
        port=CGEventTapCreate(kCGSessionEventTap,kCGHeadInsertEventTap,kCGEventTapOptionDefault,CGEventMaskBit(kCGEventScrollWheel),filter,NULL);
        if(!port){
            if(i==0)puts("Waiting for Accessibility");
            if(i>150)return 0;
            [NSThread sleepForTimeInterval:2.0];
        }
    }
    CFRunLoopSourceRef source=CFMachPortCreateRunLoopSource(NULL,port,0);
    if(!source)return 1;
    CFRunLoopAddSource(CFRunLoopGetMain(),source,kCFRunLoopCommonModes);
    multi=seenCount=readCount();
    CFRunLoopTimerRef observation=CFRunLoopTimerCreate(kCFAllocatorDefault,CFAbsoluteTimeGetCurrent()+0.25,0.25,0,0,updatePanel,NULL);
    CFRunLoopAddTimer(CFRunLoopGetMain(),observation,kCFRunLoopCommonModes);
    CFRelease(observation);
    CGEventTapEnable(port,true);
    printf("running %d\n",CGEventTapIsEnabled(port));
    [NSApp run];
    return 0;
 }
}
