#import <AppKit/AppKit.h>
int main(){@autoreleasepool{
    [NSApplication sharedApplication];
    for(int i=0;i<5;i++)for(int s=1;s<=2;s++){
        int n=(int[]){16,32,128,256,512}[i],w=n*s;
        NSBitmapImageRep *r=[[NSBitmapImageRep alloc]initWithBitmapDataPlanes:NULL pixelsWide:w pixelsHigh:w bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO colorSpaceName:NSCalibratedRGBColorSpace bytesPerRow:0 bitsPerPixel:0];
        [NSGraphicsContext saveGraphicsState];
        NSGraphicsContext.currentContext=[NSGraphicsContext graphicsContextWithBitmapImageRep:r];
        NSAffineTransform *t=[NSAffineTransform transform];[t scaleBy:w/100.];[t concat];
        NSBezierPath *back=[NSBezierPath bezierPathWithRoundedRect:NSMakeRect(9,9,82,82) xRadius:19 yRadius:19];
        [[[NSGradient alloc]initWithStartingColor:[NSColor colorWithRed:.05 green:.12 blue:.23 alpha:1] endingColor:[NSColor colorWithRed:.06 green:.29 blue:.46 alpha:1]]drawInBezierPath:back angle:90];
        CGFloat heights[]={20,32,26,46,39};
        for(int j=0;j<5;j++){
            [[NSColor colorWithRed:.32 green:.92 blue:.91 alpha:0.57+.1*j]setFill];
            [[NSBezierPath bezierPathWithRoundedRect:NSMakeRect(22+12*j,27,8,heights[j]) xRadius:3 yRadius:3]fill];
        }
        [NSGraphicsContext restoreGraphicsState];
        NSString *p=[NSString stringWithFormat:@"Icon.iconset/icon_%dx%d%@.png",n,n,s==2?@"@2x":@""];
        if(![[r representationUsingType:NSBitmapImageFileTypePNG properties:@{}]writeToFile:p atomically:YES])return 1;
    }
}return 0;}
