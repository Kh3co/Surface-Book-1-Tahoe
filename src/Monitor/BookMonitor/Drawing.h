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
