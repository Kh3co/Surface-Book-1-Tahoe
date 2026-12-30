#import "Drawing.h"
#include <stdio.h>
#include <assert.h>
#import "Detach.h"
static NSString *const agentID=@"local.sb1.BookPower";
static NSString *agentFile(void){
    return [NSHomeDirectory() stringByAppendingPathComponent:@"Library/LaunchAgents/local.sb1.BookPower.plist"];
}
static BOOL isOurs(NSDictionary *config) {
    return [config[@"Label"] isEqualToString:agentID] &&
           [config[@"ProgramArguments"] isEqual:@[NSBundle.mainBundle.executablePath]];
}
static BOOL enableLogin(BOOL enable) {
    NSString *path=agentFile();
    NSFileManager *fm=NSFileManager.defaultManager;
    if ([fm fileExistsAtPath:path] && !isOurs([NSDictionary dictionaryWithContentsOfFile:path])) return NO;
    if (!enable) return [fm removeItemAtPath:path error:nil];
    if (![fm createDirectoryAtPath:path.stringByDeletingLastPathComponent withIntermediateDirectories:YES attributes:nil error:nil]) return NO;
    NSDictionary *plist=@{@"Label":agentID,@"LimitLoadToSessionType":@"Aqua",@"RunAtLoad":@YES,
        @"ProgramArguments":@[NSBundle.mainBundle.executablePath],@"KeepAlive":@NO};
    return [plist writeToFile:path atomically:YES];
}
static void report(Reading r) {
    printf("extended=%d external=%d charging=%d total=%d rows=%d\n",r.extended,r.external,r.charging,r.total,1+(r.extended&&r.base.present));
    Pack packs[]={r.screen,r.base};
    for(int k=0;k<2;k++) {
        Pack b=packs[k];
        printf("BAT%d present=%d valid=%d level=%d state=%d mW=%d mWh=%d mV=%d full=%d design=%d cycles=%d\n",
               1+k,b.present,b.valid,level(b),b.flags,b.rate,b.now,b.mv,b.full,b.design,b.cycles);
    }
    fflush(stdout);
}
static void test(void) {
    NSMutableArray *a=[@[@1,@3000,@39000,@8000,@(0x53423101),@31,@1,@3000,@9000,@8000,@15000,@19000,@777,@31,@0,@0,@30000,@8000,@50000,@51000,@0] mutableCopy];
    Reading r=parse(a,NO,NO,-1);
    assert(r.extended && r.total==60 && r.base.present && !r.charging);
    a[6]=@2; a[16]=@50000;
    r=parse(a,YES,NO,-1);
    assert(r.total==91 && level(r.screen)==60 && level(r.base)==100 && r.charging);
    a[13]=@11; r=parse(a,YES,NO,-1); assert(!r.base.present && r.total==60);
    a[8]=@0; r=parse(a,NO,NO,50);assert(level(r.screen)==0 && r.total==0);
    a[10]=@4294967295; r=parse(a,NO,NO,15);assert(!r.screen.valid && r.total==15 && level(r.screen)==-1);
    a[4]=@0;assert(!parse(a,NO,NO,50).extended);
    assert(!parse(@[@1,@2,@3,@4],NO,YES,74).extended);
    assert(parse(nil,NO,NO,-1).total==-1);
    puts("PASS status, charging, weighted level, detach, zero, unknown, old EFI");
}
// Offline samples and a rendering of the real current status. No screen capture.
static BOOL render(Reading r, NSString *file) {
    NSBitmapImageRep *canvas=[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL pixelsWide:640 pixelsHigh:540
        bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO colorSpaceName:NSCalibratedRGBColorSpace bytesPerRow:0 bitsPerPixel:0];
    canvas.size=NSMakeSize(320,270);
    [NSGraphicsContext saveGraphicsState];
    NSGraphicsContext.currentContext=[NSGraphicsContext graphicsContextWithBitmapImageRep:canvas];
    [NSColor.whiteColor setFill];NSRectFill(NSMakeRect(0,0,320,270));

    NSArray *samples=@[bar(r)];
    Reading sample=r;
    sample.extended=YES; sample.screen=(Pack){YES,YES,2,5040,9300,8172,15000,17902,773};
    sample.base=(Pack){YES,YES,0,0,43350,8470,51000,51000,0}; sample.charging=YES; sample.external=YES; sample.total=80;
    samples=[samples arrayByAddingObject:bar(sample)];
    sample.charging=NO;sample.external=NO; sample.base.present=NO; sample.total=62;
    samples=[samples arrayByAddingObject:bar(sample)];
    for(int k=0;k<3;k++) {
        NSImage *im=samples[k];
        CGFloat x=10+k*103;
        [detachIcon(k<2) drawAtPoint:NSMakePoint(x,232) fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1];
        [im drawAtPoint:NSMakePoint(x+26,232) fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1];
    }
    [NSGraphicsContext saveGraphicsState];
    NSAffineTransform *t=[NSAffineTransform transform];[t translateXBy:19 yBy:210-detailHeight(r)];[t concat];
    [[NSColor colorWithWhite:0.963 alpha:1] setFill];
    [pill(NSMakeRect(0,0,282,detailHeight(r)),14) fill];
    details(r,NSMakeRect(0,0,282,detailHeight(r)));
    [NSGraphicsContext restoreGraphicsState];
    [NSGraphicsContext restoreGraphicsState];
    return [[canvas representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:file atomically:YES];
}
@interface Meter : NSObject <NSApplicationDelegate,NSMenuDelegate>
@property(nonatomic,strong) NSStatusItem *item;
@property(nonatomic,strong) NSStatusItem *detach;
@property(nonatomic,strong) NSPopover *hint;
@property(nonatomic,strong) NSDate *blockedUntil;
@property(nonatomic) BOOL pending;
@property(nonatomic) BOOL observedBase;
@property(nonatomic) NSInteger hintIndex;
@property(nonatomic,strong) PowerView *panel;
@property(nonatomic,strong) NSMenuItem *login;
@property(nonatomic,strong) NSTimer *timer;
@property(nonatomic,copy) NSString *lastKey;
@end
@implementation Meter
- (void)hint:(NSString *)message duration:(double)duration {
    NSInteger seq=++_hintIndex;
    [_hint close];
    NSStatusBarButton *anchor=_detach.button;
    NSTextField *text=[NSTextField labelWithString:message];
    text.font=[NSFont systemFontOfSize:13 weight:NSFontWeightMedium]; [text sizeToFit];
    NSSize size=NSMakeSize(text.frame.size.width+32,46);
    NSViewController *vc=[NSViewController new];
    vc.view=[[NSView alloc] initWithFrame:NSMakeRect(0,0,size.width,size.height)];
    [text setFrameOrigin:NSMakePoint(16,round((size.height-text.frame.size.height)*0.5))];
    [vc.view addSubview:text]; vc.preferredContentSize=size;
    _hint=[NSPopover new];_hint.contentViewController=vc;_hint.behavior=NSPopoverBehaviorTransient;
    _hint.animates=NO;
    [_hint showRelativeToRect:anchor.bounds ofView:anchor preferredEdge:NSRectEdgeMinY];
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW,(int64_t)(duration*NSEC_PER_SEC)),dispatch_get_main_queue(),^{
        if(seq==self.hintIndex) [self.hint close];
    });
}
- (void)detachClick:(id)sender {
    if(sender!=_detach.button || _pending) return;
    if(!_observedBase) { [self hint:@"底座已分离" duration:2]; return; }
    if(_blockedUntil.timeIntervalSinceNow>0) return;
    NSDate *clicked=NSDate.date;
    _pending=YES;
    _detach.button.enabled=NO;
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),^{
        BOOL sent=NO;
        NSString *error=performRequest(clicked,&sent);
        if(!sent) recordStatus(error ?: @"cancelled");
        dispatch_async(dispatch_get_main_queue(),^{
            self.pending=NO;
            self.blockedUntil=[NSDate dateWithTimeIntervalSinceNow:sent ? 8 : 1];
            if(sent && self.observedBase)
                [self hint:@"已申请分离，等分离键亮绿灯后再取下屏幕" duration:5];
            else if(error) [self hint:error duration:4];
        });
    });
}
- (void)refresh {
    Reading r=readPower();
    BOOL connected=r.extended && r.base.present;
    if(!connected) {
        // The screen or base battery may not be reporting, even with the keyboard attached.
        io_service_t cover=IOServiceGetMatchingService(kIOMasterPortDefault,IOServiceMatching("SurfaceTypeCoverHIDEventDriver"));
        if(cover) {connected=YES;IOObjectRelease(cover);}
    }
    [self showConnection:connected];
    [self showReading:r];
}
- (void)showConnection:(BOOL)connected {
    if(!_detach.button.image || _observedBase!=connected) {
        _observedBase=connected;
        [_hint close];
        _detach.button.image=detachIcon(connected);
        _detach.button.toolTip=connected ? @"分离底座 · 绿灯亮起后可取下屏幕" : @"底座已分离 · 平板模式";
        _detach.button.accessibilityLabel=connected ? @"分离底座" : @"底座已分离";
        _detach.button.accessibilityValue=connected ? @"已连接" : @"平板模式";
        if(!connected) _blockedUntil=nil;
    }
    _detach.button.enabled=!_pending && (!connected || _blockedUntil.timeIntervalSinceNow<=0);
}
- (void)showReading:(Reading)r {
    NSString *description=summary(r);
    NSString *key=[NSString stringWithFormat:@"%@/%d/%d/%d",description,r.total,r.external,r.charging];
    if(![_lastKey isEqualToString:key]) {
        _lastKey=key;
        _item.button.image=bar(r);
        _item.button.toolTip=description;
        _item.button.accessibilityLabel=@"双电池";
        _item.button.accessibilityValue=description;
    }
    NSSize wanted=NSMakeSize(282,detailHeight(r));
    if (!NSEqualSizes(_panel.frame.size,wanted)) [_panel setFrameSize:wanted];
    _panel.reading=r; _panel.needsDisplay=YES;
    _panel.accessibilityLabel=description;
}
- (void)tick:(id)sender { [self refresh]; }
- (void)wake:(NSNotification *)note { [self refresh]; }
- (void)menuWillOpen:(NSMenu *)menu {
    _login.state=isOurs([NSDictionary dictionaryWithContentsOfFile:agentFile()])?NSControlStateValueOn:NSControlStateValueOff;
    [self refresh];
}
- (void)toggle:(id)sender {
    BOOL enable=(_login.state!=NSControlStateValueOn);
    if(!enableLogin(enable)) { NSBeep();return; }
    _login.state=enable?NSControlStateValueOn:NSControlStateValueOff;
}
- (void)settings:(id)sender {
    [NSWorkspace.sharedWorkspace openURL:[NSURL URLWithString:@"x-apple.systempreferences:com.apple.Battery-Settings.extension"]];
}
- (void)quit:(id)sender { [NSApp terminate:nil]; }
- (void)applicationDidFinishLaunching:(NSNotification *)n {
    _item=[NSStatusBar.systemStatusBar statusItemWithLength:NSVariableStatusItemLength];
    _item.button.imagePosition=NSImageOnly;
    _detach=[NSStatusBar.systemStatusBar statusItemWithLength:30];
    _detach.button.imagePosition=NSImageOnly;

    _detach.button.target=self;
    _detach.button.action=@selector(detachClick:);
    [_detach.button sendActionOn:NSEventMaskLeftMouseUp];
    NSMenu *menu=[[NSMenu alloc] initWithTitle:@"双电池"];
    _panel=[[PowerView alloc] initWithFrame:NSMakeRect(0,0,282,178)];
    _panel.accessibilityElement=YES;
    _panel.accessibilityRole=NSAccessibilityStaticTextRole;
    NSMenuItem *header=[[NSMenuItem alloc] initWithTitle:@"" action:NULL keyEquivalent:@""];
    header.view=_panel; [menu addItem:header];
    [menu addItem:NSMenuItem.separatorItem];
    [menu addItemWithTitle:@"电池设置…" action:@selector(settings:) keyEquivalent:@""].target=self;
    _login=[menu addItemWithTitle:@"登录时打开" action:@selector(toggle:) keyEquivalent:@""];
    _login.target=self;
    [menu addItem:NSMenuItem.separatorItem];
    [menu addItemWithTitle:@"退出双电池" action:@selector(quit:) keyEquivalent:@"q"].target=self;
    menu.delegate=self; _item.menu=menu;
    [self refresh];
    [NSWorkspace.sharedWorkspace.notificationCenter addObserver:self selector:@selector(wake:) name:NSWorkspaceDidWakeNotification object:nil];
    _timer=[NSTimer timerWithTimeInterval:1.0 target:self selector:@selector(tick:) userInfo:nil repeats:YES];
    _timer.tolerance=0.18;
    [NSRunLoop.mainRunLoop addTimer:_timer forMode:NSRunLoopCommonModes];
}
@end
// Render and check the two image pairs without sending any device command.
static void testIcons(void) {
    Reading r=readPower();
    r.extended=YES; r.screen=(Pack){YES,YES,0,0,3100,8200,9000,9000,100};
    r.base=(Pack){YES,YES,0,0,50400,8300,50600,52000,50};
    NSImage *both=bar(r);
    r.base.present=NO;
    NSImage *single=bar(r);
    assert(NSEqualSizes(both.size,single.size));
    assert(NSEqualSizes(detachIcon(NO).size,detachIcon(YES).size));
    assert(![detachIcon(NO).TIFFRepresentation isEqualToData:detachIcon(YES).TIFFRepresentation]);
    NSLog(@"PASS tablet and attached templates differ, stable dimensions");
}
int main(int argc, const char **argv) {
    @autoreleasepool {
        if (argc==2 && !strcmp(argv[1],"--test")) {test();testDetach();return 0;}
        if (argc==2 && !strcmp(argv[1],"--check-dtx")) return probeLatch();
        if (argc==2 && !strcmp(argv[1],"--probe")) {Reading r=readPower();report(r);return r.extended?0:2;}
        if (argc==2 && !strcmp(argv[1],"--login")) return enableLogin(YES)?0:1;
        if (argc==2 && !strcmp(argv[1],"--no-login")) return enableLogin(NO)?0:1;
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
        if (argc==2 && !strcmp(argv[1],"--test-icons")) {testIcons();return 0;}
        if (argc==3 && !strcmp(argv[1],"--preview")) {
            NSAppearance.currentAppearance=[NSAppearance appearanceNamed:NSAppearanceNameAqua];
            return render(readPower(),[NSString stringWithUTF8String:argv[2]])?0:1;
        }
        if ([NSRunningApplication runningApplicationsWithBundleIdentifier:agentID].count>1) return 0;
        __attribute__((objc_precise_lifetime)) Meter *delegate=[Meter new];
        NSApp.delegate=delegate;
        [NSApp run];
        (void)delegate;
    }
    return 0;
}

