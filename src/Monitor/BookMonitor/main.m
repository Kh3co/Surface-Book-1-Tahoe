#import "Panel.h"
static BOOL attached(Reading r){
    if(r.extended&&r.base.present)return YES;
    io_service_t d=IOServiceGetMatchingService(0,IOServiceMatching("SurfaceTypeCoverHIDEventDriver"));
    if(d)IOObjectRelease(d);
    return d!=0;
}
#import "Rotation.h"
static BOOL render(Reading r,Sample s,NSString *file,BOOL dark){
    int h=height(r);
    NSAppearance.currentAppearance=[NSAppearance appearanceNamed:dark?NSAppearanceNameDarkAqua:NSAppearanceNameAqua];
    NSBitmapImageRep *canvas=[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL pixelsWide:680 pixelsHigh:(h+56)*2 bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO colorSpaceName:NSCalibratedRGBColorSpace bytesPerRow:0 bitsPerPixel:0];
    canvas.size=NSMakeSize(340,h+56);
    [NSGraphicsContext saveGraphicsState];
    NSGraphicsContext.currentContext=[NSGraphicsContext graphicsContextWithBitmapImageRep:canvas];
    [NSColor.whiteColor setFill];NSRectFill(NSMakeRect(0,0,340,h+56));
    [bar(r,s) drawAtPoint:NSMakePoint(60,h+24) fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1];
    NSAffineTransform *t=[NSAffineTransform transform];[t translateXBy:11 yBy:9];[t concat];
    [[NSColor colorWithWhite:dark?.14:.94 alpha:1] setFill];[pill(NSMakeRect(0,0,318,h),24) fill];
    panelDraw(r,s,@[],@[]);
    for(int i=0;i<2;i++){
        [NSGraphicsContext saveGraphicsState];t=[NSAffineTransform transform];[t translateXBy:63+108*i yBy:9];[t concat];
        controlDraw(i,i?YES:r.base.present,i||r.base.present,NO,i?@"自动旋转":r.base.present?@"分离底座":@"已分离");
        [NSGraphicsContext restoreGraphicsState];
    }
    [NSGraphicsContext restoreGraphicsState];
    return [[canvas representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:file atomically:YES];
}
@interface Meter:NSObject <NSApplicationDelegate,NSPopoverDelegate>
@property(strong) NSStatusItem *item;
@property(strong) NSPopover *pop;
@property(strong) MonitorView *panel;
@property(strong) RoundControl *eject,*rotate;
@property(strong) BookRotation *rotation;
@property(strong) NSTimer *poseTimer;
@property(strong) NSMenu *menu;
@property(strong) NSMenuItem *login;
@property(strong) NSTimer *timer;
@property(copy) NSString *feedback,*lastKey;
@property double until,lastSample;
@property BOOL pending,screenOff;
@end
@implementation Meter
-(void)refresh{
    if(self.screenOff)return;
    Sample s=current();Reading r=readPower();
    BOOL dock=attached(r);
    NSString *desc=F(@"CPU %@  %@\nGPU %@  %@\nRAM %@\n%@",temp(s.ct),hz(s.cf),temp(s.gt),hz(s.gf),pct(s.ram),summary(r));
    NSString *key=F(@"%@ %d %d %d",desc,r.total,r.external,r.charging);
    if(![_lastKey isEqual:key]){
        _lastKey=key;_item.button.image=bar(r,s);_item.button.toolTip=desc;
        _item.button.accessibilityLabel=@"Book Monitor";_item.button.accessibilityValue=desc;
    }
    if(!s.when){[_panel.cpu removeAllObjects];[_panel.gpu removeAllObjects];}
    else if(s.when!=self.lastSample){
        self.lastSample=s.when;
        [_panel.cpu addObject:@(s.cu)];[_panel.gpu addObject:@(s.gu)];
        if(_panel.cpu.count>30){[_panel.cpu removeObjectAtIndex:0];[_panel.gpu removeObjectAtIndex:0];}
    }
    _panel.reading=r;_panel.sample=s;
    NSSize size=NSMakeSize(318,height(r));
    if(!NSEqualSizes(size,_panel.frame.size)){[_panel setFrameSize:size];_pop.contentSize=size;}
    [self.rotation update:r];
    BOOL automatic=self.rotation.automatic;
    _rotate.attached=automatic;
    _rotate.enabled=YES;
    _rotate.title=self.rotation.fault?@"旋转异常":automatic?@"自动旋转":@"旋转锁定";
    _rotate.toolTip=self.rotation.fault?@"请重新开关自动旋转":automatic?(dock?@"分离后自动旋转，点击锁定":@"随设备旋转，点击锁定当前方向"):@"点击开启自动旋转，仅在分离后生效";
    _rotate.accessibilityLabel=@"分离后自动旋转";
    _rotate.accessibilityValue=automatic?@"开启":@"关闭";
    _rotate.needsDisplay=YES;
    _eject.attached=dock;
    if(!dock)_until=0;
    _eject.enabled=dock&&!self.pending&&monotime()>=_until;
    _eject.title=!dock?@"已分离":_pending?@"请求中":_eject.enabled?@"分离底座":_feedback;
    _eject.accessibilityLabel=_eject.title;
    _eject.needsDisplay=YES;_panel.needsDisplay=YES;
}
-(void)rotateClick:(id)sender{
    self.rotation.automatic=!self.rotation.automatic;
    [self refresh];
}
-(void)poseTick:(id)sender{
    if(!_screenOff && !_eject.attached)[self.rotation update:readPower()];
}
-(void)applicationWillTerminate:(NSNotification*)n{[self.rotation finish];}
-(void)detachClick:(id)sender{
    if(sender!=_eject||_pending||!_eject.enabled||monotime()<_until||!attached(readPower()))return;
    _pending=YES;_eject.enabled=NO;
    NSDate *time=NSDate.date;
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),^{
        BOOL sent=NO;NSString *error=performRequest(time,&sent);
        dispatch_async(dispatch_get_main_queue(),^{
            self.pending=NO;self.until=monotime()+(sent?8:3);
            self.feedback=sent?@"请等绿灯":@"请求失败";
            self.eject.toolTip=error?:@"分离键亮绿灯后再取下屏幕";
            [self refresh];
        });
    });
}
-(void)clicked:(id)sender{
    NSEvent *e=NSApp.currentEvent;
    if(e.type==NSEventTypeRightMouseUp||(e.modifierFlags&NSEventModifierFlagControl)){
        [_pop close];_login.state=isOurs([NSDictionary dictionaryWithContentsOfFile:agentFile()])?NSControlStateValueOn:NSControlStateValueOff;
        [_menu popUpMenuPositioningItem:nil atLocation:NSMakePoint(0,NSHeight(_item.button.bounds)) inView:_item.button];return;
    }
    if(_pop.shown){[_pop performClose:nil];return;}
    [self refresh];[_item.button highlight:YES];
    [_pop showRelativeToRect:_item.button.bounds ofView:_item.button preferredEdge:NSRectEdgeMinY];
}
-(void)popoverDidClose:(NSNotification*)n{[_item.button highlight:NO];}
-(void)tick:(id)sender{[self refresh];}
-(void)wake:(NSNotification*)n{_screenOff=NO;[_rotation resume];[self refresh];}
-(void)sleep:(NSNotification*)n{_screenOff=YES;[_rotation suspend];[_pop close];}
-(void)toggle:(id)sender{if(!enableLogin(_login.state!=NSControlStateValueOn))NSBeep();}
-(void)settings:(id)sender{[NSWorkspace.sharedWorkspace openURL:[NSURL URLWithString:@"x-apple.systempreferences:com.apple.Battery-Settings.extension"]];}
-(void)quit:(id)sender{[NSApp terminate:nil];}
-(void)applicationDidFinishLaunching:(NSNotification*)n{
    _rotation=[BookRotation new];
    _item=[NSStatusBar.systemStatusBar statusItemWithLength:NSVariableStatusItemLength];
    _item.button.imagePosition=NSImageOnly;_item.button.target=self;_item.button.action=@selector(clicked:);
    [_item.button sendActionOn:NSEventMaskLeftMouseUp|NSEventMaskRightMouseUp];
    _panel=[[MonitorView alloc] initWithFrame:NSMakeRect(0,0,318,height(readPower()))];
    _panel.cpu=[NSMutableArray array];_panel.gpu=[NSMutableArray array];
    for(int i=0;i<2;i++){
        RoundControl *button=[[RoundControl alloc] initWithFrame:NSMakeRect(63+108*i,9,84,78)];
        button.rotation=i;button.bordered=NO;button.enabled=YES;button.title=i?@"自动旋转":@"分离底座";
        button.accessibilityLabel=button.title;button.toolTip=i?@"仅在分离后自动旋转":@"分离键亮绿灯后再取下屏幕";
        if(!i){button.target=self;button.action=@selector(detachClick:);_eject=button;}
        else {button.target=self;button.action=@selector(rotateClick:);_rotate=button;}
        [_panel addSubview:button];
    }
    NSViewController *vc=[NSViewController new];vc.view=_panel;
    _pop=[NSPopover new];_pop.behavior=NSPopoverBehaviorTransient;_pop.contentViewController=vc;_pop.delegate=self;
    _pop.contentSize=_panel.frame.size;
    _menu=[[NSMenu alloc]initWithTitle:@"Book Monitor"];
    [_menu addItemWithTitle:@"电池设置…" action:@selector(settings:) keyEquivalent:@""].target=self;
    _login=[_menu addItemWithTitle:@"登录时打开" action:@selector(toggle:) keyEquivalent:@""];_login.target=self;
    [_menu addItem:NSMenuItem.separatorItem];
    [_menu addItemWithTitle:@"退出 Book Monitor" action:@selector(quit:) keyEquivalent:@"q"].target=self;
    NSNotificationCenter *nc=NSWorkspace.sharedWorkspace.notificationCenter;
    [nc addObserver:self selector:@selector(wake:) name:NSWorkspaceScreensDidWakeNotification object:nil];
    [nc addObserver:self selector:@selector(sleep:) name:NSWorkspaceScreensDidSleepNotification object:nil];
    [nc addObserver:self selector:@selector(wake:) name:NSWorkspaceDidWakeNotification object:nil];
    [self refresh];
    _timer=[NSTimer timerWithTimeInterval:1 target:self selector:@selector(tick:) userInfo:nil repeats:YES];
    _poseTimer=[NSTimer timerWithTimeInterval:.22 target:self selector:@selector(poseTick:) userInfo:nil repeats:YES];
    _poseTimer.tolerance=.035;[NSRunLoop.mainRunLoop addTimer:_poseTimer forMode:NSRunLoopCommonModes];
    _timer.tolerance=.08;[NSRunLoop.mainRunLoop addTimer:_timer forMode:NSRunLoopCommonModes];
}
@end
int main(int argc,const char **argv){
    @autoreleasepool{
        if(argc==2&&!strcmp(argv[1],"--rotation"))return statusRotation();
        if(argc==2&&!strcmp(argv[1],"--test")){test();testDetach();return 0;}
        if(argc==2&&!strcmp(argv[1],"--probe")){report(readPower());return probeLatch();}
        if(argc==2&&!strcmp(argv[1],"--login"))return enableLogin(YES)?0:1;
        [NSApplication sharedApplication];[NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
        if(argc==3&&!strcmp(argv[1],"--preview")){
            Reading r=readPower();Sample s=current();
            NSString *p=[NSString stringWithUTF8String:argv[2]];
            if(!render(r,s,p,NO))return 1;
            r.base.present=NO;s.factory=0;s.managed=1;
            return render(r,s,[p stringByAppendingString:@".tablet.png"],YES)?0:1;
        }
        if([NSRunningApplication runningApplicationsWithBundleIdentifier:agentID].count>1)return 0;
        __attribute__((objc_precise_lifetime)) Meter *delegate=[Meter new];
        NSApp.delegate=delegate;[NSApp run];(void)delegate;
    }
    return 0;
}
