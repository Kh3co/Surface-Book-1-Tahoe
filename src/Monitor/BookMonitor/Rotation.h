#import <notify.h>
#import "Orientation.h"
#import "Portrait.h"
#define ROTNOTE "local.sb1.BookMonitor.rotation.v1"
@protocol SBPanel
-(instancetype)initWithCGSDisplayID:(int)display;
-(void)setOrientation:(int)angle;
@end
static CGDirectDisplayID internalScreen(void){
    CGDirectDisplayID list[16];uint32_t n=0;
    if(CGGetOnlineDisplayList(16,list,&n))return 0;
    for(unsigned i=0;i<n;i++)if(CGDisplayIsBuiltin(list[i])&&CGDisplayIsOnline(list[i]))return list[i];
    return 0;
}
static BOOL rotateScreen(CGDirectDisplayID d,int a){
    @try {
        if(!d||!CGDisplayIsBuiltin(d)||!CGDisplayIsOnline(d))return NO;
        static NSBundle *framework;
        if(!framework)framework=[NSBundle bundleWithPath:@"/System/Library/PrivateFrameworks/MonitorPanel.framework"];
        if(![framework load])return NO;
        Class c=NSClassFromString(@"MPDisplay");
        if(![c instancesRespondToSelector:@selector(initWithCGSDisplayID:)]||
           ![c instancesRespondToSelector:@selector(setOrientation:)])return NO;
        id<SBPanel> display=[(id<SBPanel>)[c alloc] initWithCGSDisplayID:(int)d];
        if(!display)return NO;
        [display setOrientation:a];
        return YES;
    } @catch(NSException *e){return NO;}
}
static int statusRotation(void){
    int token;uint64_t v=0;
    if(notify_register_check(ROTNOTE,&token))return 1;
    notify_get_state(token,&v);notify_cancel(token);
    printf("deg=%d switching=%d auto=%d tablet=%d sampling=%d dock=%d error=%d pose=%d\n",
         (int)(v&3)*90,!!(v&4),!!(v&8),!!(v&16),!!(v&32),!!(v&64),!!(v&128),((int)(v>>8)&7)*90-90);
    return 0;
}
@interface BookRotation:NSObject {
    IOHIDDeviceRef _dev;
    uint8_t _buffer[128];
    Pose _pose;
    id<SBVirtual> _portrait;
    double _created,_submitted,_waitUntil,_badSince;
    int _scaleAttempts,_deferredAngle;
    BOOL _changingLayout;
    int _token,_current,_target,_candidate,_tries,_lastAttempt;
    double _lastData,_retry,_absent,_sentAt,_stable,_pause,_started;
    size_t _width,_height;
    uint64_t _published;
    BOOL _dock,_tablet,_off,_switching,_fault,_wasDock;
}
@property(nonatomic) BOOL automatic;
@property(nonatomic,readonly) BOOL fault;
-(void)update:(Reading)r;
-(void)suspend;
-(void)resume;
-(void)finish;
@end
@implementation BookRotation
static void gotPose(void *ctx,IOReturn rc,void *sender,IOHIDReportType type,uint32_t rid,uint8_t *b,CFIndex n){
    BookRotation *self=(__bridge BookRotation*)ctx;
    if(rc||sender!=self->_dev||rid!=1||type!=kIOHIDReportTypeInput||n<15||b[0]!=1||b[1]!=2||b[2]!=6||b[3])return;
    int16_t xyz[3];uint32_t tick;
    memcpy(xyz,b+8,6);memcpy(&tick,b+4,4);
    double t=monotime();
    self->_lastData=t;
    if(self->_off||!self->_tablet||!self->_automatic||self->_switching||t<self->_pause)return;
    self->_candidate=filterPose(&self->_pose,xyz[0],xyz[1],xyz[2],tick,t);
}
-(instancetype)init {
    if((self=[super init])){
        NSUserDefaults *prefs=NSUserDefaults.standardUserDefaults;
        [prefs registerDefaults:@{@"AutoRotateTablet":@YES}];
        _automatic=[prefs boolForKey:@"AutoRotateTablet"];
        _deferredAngle=-1;_token=-1;_candidate=-1;_lastAttempt=-1;_published=UINT64_MAX;
        notify_register_check(ROTNOTE,&_token);
    }return self;
}
-(void)resetPose{_pose=(Pose){0};_candidate=-1;}
-(void)publish {
    if(_token<0)return;
    uint64_t v=(_current/90)&3;
    if(_switching)v|=4;
    if(_automatic)v|=8;
    if(_tablet)v|=16;
    if(_dev)v|=32;
    if(_dock)v|=64;
    if(_fault)v|=128;
    v|=(uint64_t)(_candidate/90+(_candidate<0?0:1))<<8;
    if(_switching)v|=((uint64_t)((_sentAt+10.)*1000.))<<12;
    if(v!=_published&&!notify_set_state(_token,v)){notify_post(ROTNOTE);_published=v;}
}
-(void)stop {
    [self resetPose];
    if(!_dev)return;
    IOHIDDeviceRef device=_dev;_dev=NULL;
    IOHIDDeviceUnscheduleFromRunLoop(device,CFRunLoopGetMain(),kCFRunLoopCommonModes);
    IOHIDDeviceRegisterInputReportCallback(device,_buffer,sizeof(_buffer),NULL,NULL);
    uint8_t off[]={1,0,0,0,0,0,0,0,1,6,2,0};
    if(IOHIDDeviceSetReport(device,kIOHIDReportTypeFeature,1,off,sizeof(off)))
        IOHIDDeviceSetReport(device,kIOHIDReportTypeFeature,1,off,sizeof(off));
    closeSAM(device);
}
-(void)startSensor {
    _retry=monotime()+4;
    _dev=openSAM();
    if(!_dev){_fault=YES;return;}
    IOHIDDeviceRegisterInputReportCallback(_dev,_buffer,sizeof(_buffer),gotPose,(__bridge void*)self);
    IOHIDDeviceScheduleWithRunLoop(_dev,CFRunLoopGetMain(),kCFRunLoopCommonModes);
    uint8_t on[]={1,0,80,0,0,0,0,0,2,2,2,0};
    if(IOHIDDeviceSetReport(_dev,kIOHIDReportTypeFeature,1,on,sizeof(on))){
        [self stop];_fault=YES;return;
    }
    _lastData=_started=monotime();
}
-(void)setAutomatic:(BOOL)flag {
    _automatic=flag;
    [NSUserDefaults.standardUserDefaults setBool:flag forKey:@"AutoRotateTablet"];
    _tries=0;_retry=0;_fault=NO;
    if(!flag)[self stop];
    [self resetPose];[self publish];
}
-(BOOL)fault{return _fault;}
-(void)removePortrait:(unsigned)d{
    if(!_portrait)return;
    _changingLayout=YES;
    @try{
        if(d && CGDisplayMirrorsDisplay(d)==_portrait.displayID)sbMirror(d,0);
        _portrait=nil;
    }@finally{
        _changingLayout=NO;
        _created=_submitted=_badSince=0;
        _waitUntil=monotime()+.65;
    }
}
-(void)checkPortrait:(unsigned)d time:(double)now{
    if(now<_waitUntil)return;
    if(!_portrait){
        if(_scaleAttempts>=2||CGDisplayIsInMirrorSet(d)||!bookLayout(d,0)||
           CGDisplayPixelsWide(d)!=2000||CGDisplayPixelsHigh(d)!=3000)return;
        ++_scaleAttempts;_created=now;_submitted=_badSince=0;
        _changingLayout=YES;
        @try{_portrait=createBookPortrait(1000);}
        @catch(NSException *ignored){_portrait=nil;}
        @finally{_changingLayout=NO;}
        if(!_portrait)_waitUntil=now+3;
        return;
    }
    unsigned v=_portrait.displayID;
    if(!v||!bookLayout(d,v)){[self removePortrait:d];return;}
    if(CGDisplayMirrorsDisplay(d)==v&&CGMainDisplayID()==v&&
       CGDisplayBounds(d).size.width==1000&&CGDisplayBounds(d).size.height==1500){
        _badSince=0;return;
    }
    if(!_badSince)_badSince=now;
    if(!_submitted && now-_created>.45 && CGDisplayIsOnline(v) &&
       !CGDisplayIsInMirrorSet(d)&&!CGDisplayIsInMirrorSet(v)&&
       CGDisplayPixelsWide(v)==1000&&CGDisplayPixelsHigh(v)==1500){
        _submitted=now;_changingLayout=YES;
        int err=sbMirror(d,v);
        _changingLayout=NO;
        if(err)[self removePortrait:d];
        return;
    }
    if(now-_badSince>7 || (_submitted&&now-_submitted>4 && now-_badSince>1.2))
        [self removePortrait:d];
}
-(void)update:(Reading)r{
    if(_off||_changingLayout)return;
    double now=monotime();
    _dock=attached(r);
    BOOL knownAway=!_dock && r.extended&&r.screen.present&&!r.base.present;
    if(!knownAway)_absent=0;else if(!_absent)_absent=now;
    _tablet=knownAway && now-_absent>.68;
    if(_wasDock!=_dock){_wasDock=_dock;_tries=0;_retry=0;_fault=NO;[self resetPose];}
    if(!shouldSample(_tablet,_automatic,!_off)){
        [self stop];_retry=0;
    }else if(_dev){
        if(now-_lastData>2.4&&!_switching){[self stop];_retry=now+.6;_fault=YES;}
        else if(_lastData>_started && _tries<2)_fault=NO;
    }else if(now>=_retry)[self startSensor];
    CGDirectDisplayID d=internalScreen();
    if(!d||CGDisplayIsAsleep(d)){[self resetPose];[self publish];return;}
    int a=(int)lround(CGDisplayRotation(d));
    if(a!=0&&a!=90&&a!=180&&a!=270)return;
    _current=a;
    if(_switching){
        size_t w=CGDisplayPixelsWide(d),h=CGDisplayPixelsHigh(d);
        if(_width!=w||_height!=h||a!=_target){_width=w;_height=h;_stable=now;}
        if((a==_target && now-_stable>.85 && now-_sentAt>2.4) || now-_sentAt>9){
            _switching=NO;[self resetPose];
            _pause=now+.45;
            if(a==_target){_tries=0;_fault=NO;}else _fault=YES;
        }
        [self publish];return;
    }
    int wanted=requiredAngle(_dock,_tablet,_automatic,now-_lastData<.30?_candidate:-1);
    if(_deferredAngle>=0){
        if(now<_waitUntil){[self publish];return;}
        if(_dock)wanted=0;
        else if(_tablet&&_automatic&&wanted<0)wanted=_deferredAngle;
        _deferredAngle=-1;
    }
    BOOL portraitNow=a==90||a==270;
    BOOL leaving=wanted>=0&&wanted!=a&&now>=_pause&&(_tries<2||wanted!=_lastAttempt);
    if(!portraitNow||_dock)_scaleAttempts=0;
    if(_portrait&&(!portraitNow||_dock||leaving)){
        [self removePortrait:d];_scaleAttempts=0;
        if(leaving)_deferredAngle=wanted;
        [self publish];return;
    }
    if(portraitNow&&_tablet&&!leaving&&now>=_pause)[self checkPortrait:d time:now];
    if(wanted==a){_tries=0;_lastAttempt=-1;}
    if(wanted>=0 && wanted!=a && now>=_pause){
        if(_lastAttempt!=wanted){_lastAttempt=wanted;_tries=0;}
        if(_tries<2){
            _tries++;_sentAt=_stable=now;_switching=YES;_target=wanted;
            [self resetPose];[self publish];
            if(!rotateScreen(d,wanted)){_switching=NO;_fault=YES;_pause=now+4;}
        }
    }
    [self publish];
}
-(void)suspend{_off=YES;_absent=0;[self stop];[self publish];}
-(void)resume{_off=NO;_tries=0;_retry=0;[self resetPose];}
-(void)finish{[self stop];[self removePortrait:internalScreen()];_switching=NO;[self publish];if(_token>=0)notify_cancel(_token);_token=-1;}
@end

