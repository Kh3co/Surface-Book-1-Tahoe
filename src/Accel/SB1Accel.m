#import <Foundation/Foundation.h>
#import <IOKit/hid/IOHIDDevice.h>
#import <IOKit/IOKitLib.h>
#include <signal.h>
#include <stdio.h>
#include <math.h>
#include <time.h>
static volatile sig_atomic_t done;
static void stop(int s){done=1;}
static int seen=0,frames=0,good=0;
static uint32_t prev=0,maxDelta=0;
static double start;
static double now(void){return clock_gettime_nsec_np(CLOCK_MONOTONIC)*1.e-9;}
static void sample(uint8_t*b,CFIndex n, const char *kind){
 if(n<15||b[0]!=1)return;
 int16_t v[3];memcpy(v,b+8,6);uint32_t tick;memcpy(&tick,b+4,4);
 double g=hypot(hypot(v[0],v[1]),v[2])/1000;
 if(b[1]==2 && b[2]==6 && b[3]==0 && g>.1 && g<3 && (!frames || tick!=prev)){
    uint32_t delta=tick-prev;
    if(frames&&delta>maxDelta)maxDelta=delta;
    prev=tick;
    frames++;
    if(g>.80&&g<1.20)good++;
 }
 double t=now()-start;
 printf("%.3f %s state=%d event=%d tick=%u xyz=%d,%d,%d g=%.3f\n",t,kind,b[1],b[2],tick,v[0],v[1],v[2],g);
}
static void cb(void *p,IOReturn r,void *sender,IOHIDReportType type,uint32_t rid,uint8_t *b,CFIndex size){
 if(rid!=1||r||type!=kIOHIDReportTypeInput)return;
 seen++;sample(b,size,"R");
}
static void waitSec(double d){
 double end=now()+d;
 while(!done&&now()<end)CFRunLoopRunInMode(kCFRunLoopDefaultMode,.025,false);
}
static io_service_t svc;
static IOHIDDeviceRef dev;
int main(int argc,char**argv){@autoreleasepool{
 setvbuf(stdout,NULL,_IOLBF,0);
 int seconds=argc>1?atoi(argv[1]):5;if(seconds<1||seconds>180)return 2;
 svc=IOServiceGetMatchingService(0,IOServiceMatching("VoodooI2CHIDDevice"));
 if(!svc)return 2;
 dev=IOHIDDeviceCreate(NULL,svc);if(!dev)return 3;
 int vid=[(__bridge NSNumber*)IOHIDDeviceGetProperty(dev,CFSTR("VendorID")) intValue];
 int pid=[(__bridge NSNumber*)IOHIDDeviceGetProperty(dev,CFSTR("ProductID")) intValue];
 NSData *desc=(__bridge NSData*)IOHIDDeviceGetProperty(dev,CFSTR("ReportDescriptor"));
 if(vid!=0x45e||pid!=0x914||desc.length!=1611||memcmp(desc.bytes,"\x05\x20\x09\x01\xa1\x01\x85\x01\x05\x20\x09\x73",12))return 4;
 if(IOHIDDeviceOpen(dev,0))return 5;
 start=now();
 signal(SIGINT,stop);signal(SIGTERM,stop);signal(SIGHUP,stop);signal(SIGPIPE,SIG_IGN);
 uint8_t buf[128]={0};
 IOHIDDeviceRegisterInputReportCallback(dev,buf,sizeof buf,cb,NULL);
 IOHIDDeviceScheduleWithRunLoop(dev,CFRunLoopGetCurrent(),kCFRunLoopDefaultMode);
 waitSec(.35);
 // SAM firmware 90.1837.256 uses one-based selectors on the wire.
 // Accelerometer only. Leave the rest of SAM (including DTX) alone.
 uint8_t off[12]={1,0,0,0,0,0,0,0,1,6,2,0};
 uint8_t on[12]={1,0,80,0,0,0,0,0,2,2,2,0};
 IOReturn enable=0,disable=0;
 if(!done){
   enable=IOHIDDeviceSetReport(dev,kIOHIDReportTypeFeature,1,on,sizeof on);
   printf("enable=%08x\n",enable);
   if(!enable)waitSec(seconds);
   disable=IOHIDDeviceSetReport(dev,kIOHIDReportTypeFeature,1,off,sizeof off);
   if(disable) disable=IOHIDDeviceSetReport(dev,kIOHIDReportTypeFeature,1,off,sizeof off);
   printf("off=%08x\n",disable);
   waitSec(.35);
 }
 printf("seen=%d valid=%d near1g=%d max_tick_gap=%u\n",seen,frames,good,maxDelta);
 IOHIDDeviceUnscheduleFromRunLoop(dev,CFRunLoopGetCurrent(),kCFRunLoopDefaultMode);
 IOHIDDeviceClose(dev,0);CFRelease(dev);IOObjectRelease(svc);return (enable||disable||!frames)?6:0;
}}

