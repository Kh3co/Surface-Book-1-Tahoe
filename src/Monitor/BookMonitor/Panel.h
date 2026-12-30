#import "Base.h"
#include "Stats.h"
#define F(...) [NSString stringWithFormat:__VA_ARGS__]
static NSString *temp(int v){return v<=0?@"—":F(@"%d°C",v);}
static NSString *hz(int v){return v<0?@"—":v==0?@"空闲":F(@"%d MHz",v);}
static NSString *ratlText(Sample s){return s.ratl<0?@"未知":s.ratl?@"正在限频":@"未触发";}
static NSString *factoryText(Sample s){
    if(s.factory<0)return @"未知";
    if(!s.factory)return @"关闭 · 原厂风扇";
    return (s.managed&2)?@"开启":@"开启 · 自动";
}
static Sample current(void){
    Sample s={};
    if(!getSample(&s)){s.ct=s.cf=s.gt=s.gf=s.cu=s.gu=s.ram=s.rpm=s.ratl=s.factory=s.fanMode=-1;}
    return s;
}
static void center(NSString *s,NSFont *f,NSColor *c,CGFloat mid,CGFloat y){
    CGFloat width=[s sizeWithAttributes:@{NSFontAttributeName:f}].width;
    label(s,f,c,mid-width/2,y,NO);
}
static NSImage *bar(Reading r,Sample s){
    BOOL dual=r.extended&&r.base.present;
    NSFont *font=digits(9.5,NSFontWeightSemibold);
    NSArray *a=@[F(@"CPU  %@",temp(s.ct)),F(@"GPU  %@",temp(s.gt)),@"RAM",pct(r.extended?level(r.screen):r.total)];
    NSArray *b=@[hz(s.cf),hz(s.gf),pct(s.ram),pct(level(r.base))];
    NSImage *image=[NSImage imageWithSize:NSMakeSize(217,22) flipped:NO drawingHandler:^BOOL(NSRect rect){
        CGFloat xs[]={26,86,134,202};
        for(int i=0;i<4;i++){
            BOOL two=i!=3||dual;
            center(a[i],font,NSColor.blackColor,xs[i],two?15.5:10.5);
            if(two)center(b[i],font,NSColor.blackColor,xs[i],5.5);
        }
        [NSGraphicsContext saveGraphicsState];
        NSAffineTransform *tr=[NSAffineTransform transform];[tr translateXBy:157 yBy:0];[tr concat];battery(r);
        [NSGraphicsContext restoreGraphicsState];return YES;
    }];
    image.template=YES;return image;
}
static void icon(NSImage *image,CGFloat x,CGFloat y,CGFloat side,NSColor *color){
    if(image.size.width<=0||image.size.height<=0)return;
    CGFloat k=side/MAX(image.size.width,image.size.height);
    NSRect r=NSMakeRect(x-image.size.width*k/2,y-image.size.height*k/2,image.size.width*k,image.size.height*k);
    [NSGraphicsContext saveGraphicsState];
    CGContextRef c=NSGraphicsContext.currentContext.CGContext;
    CGContextBeginTransparencyLayer(c,NULL);
    [image drawInRect:r fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1 respectFlipped:NO hints:nil];
    [color setFill];NSRectFillUsingOperation(r,NSCompositingOperationSourceIn);
    CGContextEndTransparencyLayer(c);
    [NSGraphicsContext restoreGraphicsState];
}
static NSImage *symbol(NSString *name){return [NSImage imageWithSystemSymbolName:name accessibilityDescription:nil];}
static NSFont *boldUI(CGFloat h){return [NSFont systemFontOfSize:h weight:NSFontWeightSemibold];}
static NSColor *ink(void){return NSColor.labelColor;}
static NSColor *muted(void){return NSColor.secondaryLabelColor;}
static void line(CGFloat y){[[ink() colorWithAlphaComponent:.17] setFill];NSRectFill(NSMakeRect(17,y,284,.5));}
static void packRow(Pack p,BOOL base,CGFloat y){
    icon(symbol(base?@"keyboard":@"ipad"),26,y,18,ink());
    label(base?@"底座":@"屏幕",boldUI(13),ink(),42,y,NO);
    label(pct(level(p)),digits(13,NSFontWeightSemibold),ink(),301,y,YES);
    NSRect rect=NSMakeRect(17,y-18,284,6);
    [[ink() colorWithAlphaComponent:.10] setFill];[pill(rect,3) fill];
    if(level(p)>0){
        rect.size.width=MAX(4,rect.size.width*level(p)/100.);
        [(level(p)<=10?NSColor.systemRedColor:level(p)<=20?NSColor.systemOrangeColor:NSColor.systemGreenColor) setFill];[pill(rect,3) fill];
    }
    NSString *detail=state(p);
    if(p.valid&&p.rate>0&&(p.flags&3))detail=F(@"%@ · %.1f W",detail,p.rate/1000.);
    label(detail,digits(11.5,NSFontWeightRegular),muted(),17,y-31,NO);
    if(p.valid)label(F(@"%.1f / %.1f Wh",p.now/1000.,p.full/1000.),digits(11.5,NSFontWeightRegular),muted(),301,y-31,YES);
}
static void chart(NSArray *samples,NSColor *color,CGFloat y){
    NSBezierPath *l=[NSBezierPath bezierPath];l.lineWidth=1.6;l.lineCapStyle=NSLineCapStyleRound;l.lineJoinStyle=NSLineJoinStyleRound;
    CGFloat start=110+(30-samples.count)*3.35,x=start;
    for(NSNumber *n in samples){
        NSPoint pt=NSMakePoint(x,y-14+.29*MAX(0,n.intValue));
        if(x==start)[l moveToPoint:pt];else [l lineToPoint:pt];
        x+=3.35;
    }
    if(samples.count>1){
        NSBezierPath *fill=[l copy];[fill lineToPoint:NSMakePoint(x-3.35,y-15)];[fill lineToPoint:NSMakePoint(start,y-15)];[fill closePath];
        [[[NSGradient alloc] initWithStartingColor:[color colorWithAlphaComponent:.04] endingColor:[color colorWithAlphaComponent:.27]] drawInBezierPath:fill angle:90];
        [color setStroke];[l stroke];
    }
}
static void metric(BOOL cpu,Sample s,NSArray *samples,CGFloat y){
    label(cpu?@"CPU":@"GPU",boldUI(13),ink(),17,y+8,NO);
    label(cpu?@"Core i5-6300U":@"HD Graphics 520",[NSFont systemFontOfSize:11.2],muted(),17,y-9,NO);
    chart(samples,cpu?NSColor.systemBlueColor:NSColor.systemPurpleColor,y);
    label(F(@"%@ · %@",pct(cpu?s.cu:s.gu),temp(cpu?s.ct:s.gt)),digits(12.5,NSFontWeightSemibold),ink(),301,y+8,YES);
    label(hz(cpu?s.cf:s.gf),digits(11.5,NSFontWeightRegular),muted(),301,y-9,YES);
}
static void row(NSString *name,NSImage *sym,NSString *value,NSColor *dot,CGFloat y){
    icon(sym,26,y,17,muted());
    label(name,[NSFont systemFontOfSize:12.7 weight:NSFontWeightMedium],ink(),42,y,NO);
    NSFont *font=digits(12,NSFontWeightMedium);
    label(value,font,ink(),301,y,YES);
    if(dot){
        CGFloat left=301-[value sizeWithAttributes:@{NSFontAttributeName:font}].width;
        [dot setFill];[pill(NSMakeRect(left-14,y-2.5,7,7),3.5) fill];
    }
}
static int height(Reading r){return 446+(r.extended&&r.base.present?64:0);}
static void panelDraw(Reading r,Sample s,NSArray *cpu,NSArray *gpu){
    CGFloat h=height(r);
    label(@"电池",boldUI(14),ink(),17,h-25,NO);
    NSString *ac=r.external?@"电源适配器":@"电池供电";
    label(ac,[NSFont systemFontOfSize:11.5],muted(),301,h-25,YES);
    if(r.external)icon(symbol(@"bolt.fill"),235,h-24,12,NSColor.systemGreenColor);
    if(r.extended){packRow(r.screen,NO,h-56);if(r.base.present)packRow(r.base,YES,h-120);}
    else label(F(@"系统总电量  %@ · 等待双电池数据",pct(r.total)),boldUI(12),muted(),17,h-62,NO);
    line(342);
    label(@"性能",boldUI(14),ink(),17,319,NO);
    if(!(s.managed&1))label(s.when?@"系统调频":@"等待服务",[NSFont systemFontOfSize:11],muted(),301,319,YES);
    metric(YES,s,cpu,285);metric(NO,s,gpu,236);
    NSString *rpm=s.rpm<0?@"—":F(@"%@ RPM",[NSNumberFormatter localizedStringFromNumber:@(s.rpm) numberStyle:NSNumberFormatterDecimalStyle]);
    row(@"风扇",symbol(@"fanblades")?:symbol(@"wind"),rpm,nil,194);
    if(s.rpm>=0)label(pct(MIN(100,(s.rpm+51)/102)),digits(11.5,NSFontWeightRegular),muted(),213,194,YES);
    row(@"RATL",symbol(@"gauge")?:symbol(@"speedometer"),ratlText(s),s.ratl<0?NSColor.systemGrayColor:s.ratl?NSColor.systemOrangeColor:NSColor.systemGreenColor,162);
    row(@"Manufacturing Mode",symbol(@"cpu")?:symbol(@"gearshape"),factoryText(s),s.factory==1?NSColor.systemGreenColor:NSColor.systemGrayColor,130);
    line(104);
}
static void controlDraw(BOOL rotation,BOOL attached,BOOL enabled,BOOL pressed,NSString *title){
    BOOL active=rotation&&attached;
    NSRect circle=NSMakeRect(19,27,46,46);
    NSColor *color=enabled?ink():muted();
    [NSGraphicsContext saveGraphicsState];
    NSShadow *shadow=[NSShadow new];shadow.shadowBlurRadius=4;shadow.shadowOffset=NSMakeSize(0,-1);shadow.shadowColor=[NSColor colorWithWhite:0 alpha:.16];[shadow set];
    BOOL dark=[[NSAppearance.currentAppearance bestMatchFromAppearancesWithNames:@[NSAppearanceNameAqua,NSAppearanceNameDarkAqua]] isEqual:NSAppearanceNameDarkAqua];
    [(active||pressed?NSColor.systemBlueColor:[NSColor colorWithWhite:1 alpha:dark?.16:enabled?.86:.44]) setFill];[pill(circle,23) fill];
    [NSGraphicsContext restoreGraphicsState];
    icon(rotation?(active?(symbol(@"rotate.right")?:symbol(@"arrow.clockwise")):symbol(@"lock.rotation")):detachIcon(attached),42,50,25,active||pressed?NSColor.whiteColor:color);
    center(title,[NSFont systemFontOfSize:11.5],color,42,13);
}
@interface RoundControl:NSButton
@property BOOL rotation,attached;
@end
@implementation RoundControl
-(BOOL)isFlipped{return NO;}
-(void)drawRect:(NSRect)dirty{controlDraw(_rotation,_attached,self.enabled,self.highlighted,self.title);}
@end
@interface MonitorView:NSView
@property Reading reading;
@property Sample sample;
@property (strong) NSMutableArray *cpu,*gpu;
@end
@implementation MonitorView
-(void)drawRect:(NSRect)r{panelDraw(_reading,_sample,_cpu,_gpu);}
@end

