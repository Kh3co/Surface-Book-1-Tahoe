#import <AppKit/AppKit.h>
#import <IOKit/IOKitLib.h>
#import <math.h>

static io_service_t dev;
static uint32_t readGT(CFStringRef key) {
    if(!dev)return UINT32_MAX;
    NSNumber *v=CFBridgingRelease(IORegistryEntryCreateCFProperty(dev,key,0,0));
    return [v isKindOfClass:NSNumber.class]?v.unsignedIntValue:UINT32_MAX;
}
static int mhz(unsigned r) { return (r*50+1)/3; }
static NSString *value(int n) {return n>0?[NSString stringWithFormat:@"%d MHz",n]:@"—";}

@interface Plot:NSView
@property(nonatomic) int cap;
-(void)add:(int)x;
@end
@implementation Plot {
    int trace[30];
}
-(void)add:(int)x {
    memmove(trace,trace+1,sizeof(trace)-sizeof(int));trace[29]=x;
    self.needsDisplay=YES;
}
-(void)drawRect:(NSRect)rect {
    NSRect b=self.bounds;
    [[NSColor.controlBackgroundColor colorWithAlphaComponent:0.65]setFill];
    [[NSBezierPath bezierPathWithRoundedRect:b xRadius:9 yRadius:9]fill];
    CGFloat h=b.size.height-26, w=b.size.width-66;
    for(int i=0;i<3;i++){
        CGFloat y=round(13+h*i/2)+0.5;
        [NSColor.separatorColor setStroke];
        [NSBezierPath strokeLineFromPoint:NSMakePoint(10,y) toPoint:NSMakePoint(10+w,y)];
        NSString *s=[NSString stringWithFormat:@"%d",self.cap*i/2];
        [s drawAtPoint:NSMakePoint(w+18,y-7) withAttributes:@{NSFontAttributeName:[NSFont monospacedDigitSystemFontOfSize:11 weight:NSFontWeightRegular],NSForegroundColorAttributeName:NSColor.secondaryLabelColor}];
    }
    for(int i=0;i<30;i++){
        if(trace[i]<=0)continue;
        CGFloat x=10+w*i/30+1.5;
        [NSColor.systemTealColor setFill];
        [[NSBezierPath bezierPathWithRoundedRect:NSMakeRect(x,13,w/30-3,h*MIN(trace[i],self.cap)/self.cap) xRadius:2.5 yRadius:2.5]fill];
    }
}
@end
@interface Monitor:NSObject<NSApplicationDelegate>
@end
@implementation Monitor {
    NSWindow *win;
    NSTextField *freq,*temp,*peak,*hint,*limit;
    Plot *plot;
    int top,reason,sum,count,valid;
    double t;
}
-(NSTextField*)label:(NSString*)s x:(int)x y:(int)y width:(int)w size:(int)fs detail:(BOOL)detail {
    NSTextField *a=[NSTextField labelWithString:s];
    a.font=[NSFont monospacedDigitSystemFontOfSize:fs weight:detail?NSFontWeightRegular:NSFontWeightSemibold];
    a.textColor=detail?NSColor.secondaryLabelColor:NSColor.labelColor;
    a.frame=NSMakeRect(x,y,w,ceil(fs*1.55));
    [win.contentView addSubview:a];return a;
}
-(void)applicationDidFinishLaunching:(NSNotification*)note {
    dev=IOServiceGetMatchingService(kIOMasterPortDefault,IOServiceMatching("SB1GTClock"));
    uint32_t caps=readGT(CFSTR("GTFrequencyCaps"));
    int max=(caps&255)*50;
    bool ready=dev && max>0 && max<=1500;
    win=[[NSWindow alloc]initWithContentRect:NSMakeRect(0,0,474,316) styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskMiniaturizable backing:NSBackingStoreBuffered defer:NO];
    win.title=@"核显频率  ·  Intel HD Graphics 520";
    win.releasedWhenClosed=NO;
    [self label:@"核显频率  ·  1 秒活跃均值" x:22 y:276 width:188 size:12 detail:YES];
    [self label:@"本次峰值" x:218 y:276 width:104 size:12 detail:YES];
    [self label:@"核显温度" x:358 y:276 width:94 size:12 detail:YES];
    freq=[self label:@"—" x:20 y:225 width:195 size:30 detail:NO];
    peak=[self label:@"—" x:218 y:231 width:138 size:20 detail:NO];
    temp=[self label:@"—" x:358 y:231 width:100 size:20 detail:NO];
    plot=[[Plot alloc]initWithFrame:NSMakeRect(22,89,430,126)];
    plot.cap=ready?max:1000;
    [win.contentView addSubview:plot];
    [self label:@"最近 30 秒  /  MHz" x:22 y:59 width:176 size:12 detail:YES];
    limit=[self label:ready?[NSString stringWithFormat:@"动态上限   %d MHz",max]:@"" x:264 y:59 width:188 size:12 detail:YES];
    limit.alignment=NSTextAlignmentRight;
    hint=[self label:ready?@"正在读取核显硬件状态…":@"未检测到传感器，请使用 Test27 启动。" x:22 y:18 width:430 size:13 detail:YES];
    freq.toolTip=@"直接读取 Intel GT Slice 时钟。每秒更新一次，平均值不计入空闲样本。";
    peak.toolTip=@"从打开窗口起，采样捕获的最高瞬时频率。";
    limit.toolTip=@"Intel RP0 动态上限。计算单元持续工作时，最高档通常低一到两档。";
    plot.toolTip=@"每列一秒，最右为当前值。空白表示空闲或无有效样本。";
    [win center];[win makeKeyAndOrderFront:nil];[NSApp activateIgnoringOtherApps:YES];
    if(ready){
        t=NSProcessInfo.processInfo.systemUptime;
        NSTimer *timer=[NSTimer timerWithTimeInterval:0.025 target:self selector:@selector(sample:) userInfo:nil repeats:YES];
        timer.tolerance=0.004;
        [NSRunLoop.mainRunLoop addTimer:timer forMode:NSRunLoopCommonModes];
    }
}
-(void)sample:(NSTimer*)timer {
    double now=NSProcessInfo.processInfo.systemUptime;
    if(now-t>2){sum=count=valid=reason=0;t=now; for(int j=0;j<30;j++)[plot add:0];}
    uint32_t raw=readGT(CFSTR("GTPerformanceStatus"));
    int f=mhz((raw>>17)&511);
    if(raw!=UINT32_MAX&&f<=plot.cap){
        valid++;
        if(f>0){
            sum+=f;count++;top=MAX(top,f);
            uint32_t v=readGT(CFSTR("GTLimitReasons"));
            if(v!=UINT32_MAX)reason|=v&0xDE3;
        }
    }
    if(now-t<0.99)return;
    t=now;
    int avg=count?(sum+count/2)/count:0;
    [plot add:avg];
    freq.stringValue=!valid?@"—":count?value(avg):@"空闲";
    peak.stringValue=value(top);
    uint32_t cel=readGT(CFSTR("GTTemperature"));
    temp.stringValue=cel>0&&cel<125?[NSString stringWithFormat:@"%u °C",cel]:@"—";
    NSString *why=@"本秒未检测到温度或功耗限制";
    if(!valid)why=@"本秒没有有效读数";
    else if(!count)why=@"本秒未采到活跃频率";
    else if(reason&0x63)why=@"本秒检测到温度或热保护信号";
    else if(reason&0xc00)why=@"本秒检测到功耗限制";
    else if(reason&0x180)why=@"本秒检测到供电或其他限制";
    hint.stringValue=why;
    sum=count=valid=reason=0;
}
-(BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication*)app{return YES;}
-(void)applicationWillTerminate:(NSNotification*)note {if(dev)IOObjectRelease(dev);}
@end
int main(int argc,char**argv){@autoreleasepool{
    [NSApplication sharedApplication];
    [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
    NSMenu *bar=[NSMenu new];NSMenuItem *item=[NSMenuItem new];[bar addItem:item];item.submenu=[NSMenu new];
    [item.submenu addItemWithTitle:@"退出核显频率" action:@selector(terminate:) keyEquivalent:@"q"];
    NSApp.mainMenu=bar;
    __attribute__((objc_precise_lifetime)) Monitor *m=[Monitor new];
    NSApp.delegate=m;[NSApp run];
}return 0;}

