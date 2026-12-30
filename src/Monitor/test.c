#include "BookMonitor/Orientation.h"
#include "Touch/map.h"
#include <assert.h>
#include <stdio.h>
int main(){
 Pose p={0};
 int x[]={-5,911,51,-970,-4,0},y[]={-1003,-97,-898,-189,-1002,1000},z[]={-257,-425,-495,-158,-257,0},angles[]={0,90,0,270,0,180};
 uint32_t ts=100;
 for(int j=0;j<6;j++){
    int a;
    for(int i=0;i<10;i++){
        a=filterPose(&p,x[j],y[j],z[j],ts,ts*.001);ts+=75;
        if(i<6)assert(a==-1);
    }
    assert(a==angles[j]);
 }
 assert(gravityAngle(0,0,-1000)==-1);
 assert(gravityAngle(-703,-705,0)==-1);
 assert(gravityAngle(1500,0,0)==-1);
 assert(filterPose(&p,0,1000,0,ts+600,(ts+600)*.001)==-1);
 assert(shouldSample(1,1,1)&&!shouldSample(0,1,1)&&!shouldSample(1,0,1)&&!shouldSample(1,1,0));
 for(int a=0;a<360;a+=90)for(int v=0;v<2;v++){
    assert(requiredAngle(1,0,v,a)==0&&requiredAngle(0,0,v,a)==-1);
    assert(requiredAngle(0,1,v,a)==(v?a:-1));
 }
 for(int i=0;i<4;i++){
    uint8_t a[52]={64,1,0,0,0,0,3,10,0,67,5},o[52];
    a[51]=2;memcpy(o,a,52);
    mapPanel(a,i);assert(a[51]==2&&a[6]==3);
    mapPanel(a,(4-i)%4);
    assert(!memcmp(o,a,52));
 }
 puts("PASS poses, debounce, reattach, lock, sleep, two-touch mapping");
}
