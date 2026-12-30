#pragma once
#include <stdint.h>
#include <math.h>
// Device rotation, measured clockwise as viewed from the front.
typedef struct { int angle,count; double since,last; int x,y,z; uint32_t tick; } Pose;
static inline int gravityAngle(int x,int y,int z){
    double a=fabs((double)x),b=fabs((double)y),c=fabs((double)z);
    double g=a*a+b*b+c*c;
    if(g<760.*760. || g>1250.*1250.)return -1;
    if(b>1.74*a && b>.84*c)return y<0?0:180;
    if(b<.57*a && a>.84*c)return x>0?90:270;
    return -1;
}
static inline int filterPose(Pose *p,int x,int y,int z,uint32_t tick,double now){
    if(p->last && tick==p->tick)return -1;
    int a=gravityAngle(x,y,z);
    double dx=x-p->x,dy=y-p->y,dz=z-p->z;
    if(!p->count || a<0 || a!=p->angle || now-p->last>.35 ||
       tick-p->tick>350 || dx*dx+dy*dy+dz*dz>150.*150.) {
        p->since=now;p->count=0;
    }
    p->angle=a;p->last=now;p->x=x;p->y=y;p->z=z;p->tick=tick;
    if(a<0)return -1;
    if(p->count<100)++p->count;
    return p->count>=6 && now-p->since>=.48?a:-1;
}
static inline int shouldSample(int confirmedTablet,int autoOn,int screenOn){
    return confirmedTablet && autoOn && screenOn;
}
static inline int requiredAngle(int docked,int tablet,int autoOn,int candidate){
    if(docked)return 0;
    return tablet && autoOn?candidate:-1;
}
