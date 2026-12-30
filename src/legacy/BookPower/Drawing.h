#import <AppKit/AppKit.h>
#import "Power.h"
static NSBezierPath *pill(NSRect f,CGFloat radius) {
    return [NSBezierPath bezierPathWithRoundedRect:f xRadius:radius yRadius:radius];
}
static NSFont *digits(CGFloat size, NSFontWeight weight) {
    return [NSFont monospacedDigitSystemFontOfSize:size weight:weight];
}
// Center relative to the cap height. AppKit's layout box includes extra leading.
static void label(NSString *str, NSFont *font, NSColor *ink, CGFloat x, CGFloat cy, BOOL right) {
    NSDictionary *a=@{NSFontAttributeName:font,NSForegroundColorAttributeName:ink};
    CGFloat w=[str sizeWithAttributes:a].width;
    CGFloat baseline=cy-(font.capHeight/2.0);
    CGFloat bottom=baseline+font.descender;
    [str drawAtPoint:NSMakePoint(round(2*(right?x-w:x))/2, round(2*bottom)/2) withAttributes:a];
}
// A 25 pt template. Filled portion uses total stored energy, not a mean of percentages.
static void battery(Reading r) {
    NSColor *ink=NSColor.blackColor;
    [[ink colorWithAlphaComponent:0.6] setStroke];
    NSBezierPath *shell=pill(NSMakeRect(0.75,5.25,22,11.5),3.1);
    shell.lineWidth=1.15;[shell stroke];
    [[ink colorWithAlphaComponent:0.58] setFill];
    [pill(NSMakeRect(24,9,1.6,4),0.8) fill];
    [ink setFill];
    if(r.total>0) {
        CGFloat width=MAX(1.6, MIN(19,19*r.total/100.0));
        [pill(NSMakeRect(2.25,6.75,width,8.5),MIN(1.8,width/2)) fill];
    }
    if(!r.charging && !r.external) return;
    [NSGraphicsContext saveGraphicsState];
    NSBezierPath *mark=[NSBezierPath bezierPath];
    if(r.charging) {
        NSPoint bolt[]={{13.25,18.8},{7.1,10.25},{11.2,10.25},{10.1,3.2},{16.4,12.0},{12.3,12.0}};
        [mark appendBezierPathWithPoints:bolt count:6];[mark closePath];
    } else {
        // A plug denotes external power with no active charging.
        [mark appendBezierPath:pill(NSMakeRect(8.5,8.25,6.5,4.15),1.5)];
        for (int i=0;i<2;++i)
            [mark appendBezierPath:pill(NSMakeRect(9.4+3.4*i,11.8,1.3,3.55),0.6)];
        [mark appendBezierPath:pill(NSMakeRect(11.05,6.7,1.4,2.5),0.5)];
    }
    CGContextRef c=NSGraphicsContext.currentContext.CGContext;
    CGContextSetBlendMode(c,kCGBlendModeClear);
    mark.lineJoinStyle=NSLineJoinStyleRound; mark.lineWidth=2.3;
    [mark stroke];[mark fill];
    CGContextSetBlendMode(c,kCGBlendModeNormal);
    [ink setFill]; [mark fill];
    [NSGraphicsContext restoreGraphicsState];
}
static NSImage *bar(Reading r) {
    BOOL pair=r.extended && r.base.present;
    // Use the original 100% two-line width for both layouts. A single row
    // uses the largest figure size which fits in the same column.
    NSFont *compact=digits(10.25,NSFontWeightSemibold);
    CGFloat column=ceil([@"100%" sizeWithAttributes:@{NSFontAttributeName:compact}].width);
    NSFont *font=pair?compact:digits(13,NSFontWeightMedium);
    NSString *top=pct(r.extended?level(r.screen):r.total), *lower=pct(level(r.base));
    if(!pair) {
        while(font.pointSize>10.25 && [top sizeWithAttributes:@{NSFontAttributeName:font}].width>column)
            font=digits(font.pointSize-0.25,NSFontWeightMedium);
    }
    CGFloat width=column+31;
    NSImage *im=[NSImage imageWithSize:NSMakeSize(width,22) flipped:NO drawingHandler:^BOOL(NSRect rect) {
        battery(r);
        // Two-row 10.25 pt SF digits rasterize one point above the target
        // using NSString's line-box metrics on the 2x Surface Book display.
        const CGFloat mid=NSMidY(rect)-(pair?1.0:0.0);
        const CGFloat halfGap=pair?5.4:0.0;
        label(top,font,NSColor.blackColor,width-0.5,mid+halfGap,YES);
        if (pair) label(lower,font,NSColor.blackColor,width-0.5,mid-halfGap,YES);
        return YES;
    }];
    im.template=YES; im.accessibilityDescription=summary(r);
    return im;
}
static NSString *packDetails(Pack b){
    if (!b.present || !b.valid) return state(b);
    NSString *s=[NSString stringWithFormat:@"%@  ·  %.1f / %.1f Wh",state(b),b.now/1000.,b.full/1000.];
    if (b.rate>0 && (b.flags&3)) s=[s stringByAppendingFormat:@"  ·  %.1f W",b.rate/1000.];
    return s;
}
static CGFloat detailHeight(Reading r){return r.extended?(r.base.present?178:110):78;}
static void detailRow(Pack b, BOOL base, CGFloat y) {
    NSColor *text=NSColor.labelColor,*secondary=NSColor.secondaryLabelColor;
    NSImage *sym=[NSImage imageWithSystemSymbolName:base?@"keyboard":@"ipad.landscape" accessibilityDescription:nil];
    NSSize size=sym.size;
    if(size.width>0 && size.height>0) {
        CGFloat ratio=MIN(18/size.width,14/size.height);
        NSRect frame=NSMakeRect(24-size.width*ratio*0.5,y-size.height*ratio*0.5,size.width*ratio,size.height*ratio);
        [NSGraphicsContext saveGraphicsState];
        CGContextRef ctx=NSGraphicsContext.currentContext.CGContext;
        CGContextBeginTransparencyLayer(ctx,NULL);
        [sym drawInRect:frame];
        [text setFill];NSRectFillUsingOperation(frame,NSCompositingOperationSourceIn);
        CGContextEndTransparencyLayer(ctx);
        [NSGraphicsContext restoreGraphicsState];
    }
    label(base?@"底座":@"屏幕",[NSFont systemFontOfSize:13 weight:NSFontWeightMedium],text,40,y,NO);
    label(pct(level(b)),digits(14,NSFontWeightSemibold),text,267,y,YES);
    NSRect track=NSMakeRect(15,y-19,252,6);
    [[NSColor.labelColor colorWithAlphaComponent:0.105] setFill];[pill(track,3) fill];
    if(b.valid && level(b)>0){
        NSColor *fill=level(b)<=10?NSColor.systemRedColor:level(b)<=20?NSColor.systemOrangeColor:NSColor.systemGreenColor;
        [fill setFill];track.size.width=MAX(4,track.size.width*level(b)/100.);[pill(track,3) fill];
    }
    label(packDetails(b),digits(11,NSFontWeightRegular),secondary,15,y-33,NO);
}
static void details(Reading r,NSRect bounds) {
    CGFloat h=bounds.size.height;
    label(@"电池",[NSFont systemFontOfSize:14 weight:NSFontWeightSemibold],NSColor.labelColor,15,h-17,NO);
    NSString *ac=r.external?@"电源适配器":@"电池供电";
    label([NSString stringWithFormat:@"%@  ·  %@",ac,pct(r.total)],digits(11.5,NSFontWeightRegular),NSColor.secondaryLabelColor,267,h-17,YES);
    [NSColor.separatorColor setFill];NSRectFill(NSMakeRect(15,h-33,252,0.5));
    if (r.extended) {
        detailRow(r.screen,NO,h-51);
        if(r.base.present) detailRow(r.base,YES,h-119);
    } else {
        label(@"等待双电池数据，暂显系统总电量",[NSFont systemFontOfSize:12],NSColor.secondaryLabelColor,15,h-53,NO);
    }
}
@interface PowerView : NSView
@property(nonatomic) Reading reading;
@end
@implementation PowerView
- (void)drawRect:(NSRect)rect { details(_reading,self.bounds); }
@end
