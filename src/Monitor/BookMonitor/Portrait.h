#import <CoreGraphics/CoreGraphics.h>
@protocol SBVirtual <NSObject>
@property(nonatomic) unsigned vendorID,productID,serialNum,maxPixelsWide,maxPixelsHigh,hiDPI;
@property(nonatomic) CGSize sizeInMillimeters;
@property(nonatomic) CGPoint whitePoint,redPrimary,greenPrimary,bluePrimary;
@property(nonatomic,strong) NSString *name;
@property(nonatomic,strong) NSArray *modes;
@property(nonatomic,strong) id queue;
@property(nonatomic,readonly) unsigned displayID;
-(instancetype)initWithDescriptor:(id)desc;
-(instancetype)initWithWidth:(unsigned)width height:(unsigned)height refreshRate:(double)rate;
-(BOOL)applySettings:(id)settings;
@end
static id<SBVirtual> createBookPortrait(unsigned w){
    unsigned h=w*3/2;
    id<SBVirtual> q=[NSClassFromString(@"CGVirtualDisplayDescriptor") new];
    if(!q)return nil;
    q.queue=dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0);
    q.name=@"Book Portrait";
    q.whitePoint=CGPointMake(.3127,.3290);
    q.redPrimary=CGPointMake(.64,.33); q.greenPrimary=CGPointMake(.30,.60); q.bluePrimary=CGPointMake(.15,.06);
    q.maxPixelsWide=w*2;q.maxPixelsHigh=h*2;
    q.sizeInMillimeters=CGSizeMake(190,285);
    q.vendorID=0x5342;q.productID=43;q.serialNum=490000+w;
    id<SBVirtual> v=[(id<SBVirtual>)[NSClassFromString(@"CGVirtualDisplay") alloc] initWithDescriptor:q];
    id mode=[(id<SBVirtual>)[NSClassFromString(@"CGVirtualDisplayMode") alloc] initWithWidth:w height:h refreshRate:60.];
    id<SBVirtual> settings=[NSClassFromString(@"CGVirtualDisplaySettings") new];
    if(!mode||!settings||!v)return nil;
    settings.hiDPI=1;settings.modes=@[mode];
    return [v applySettings:settings]?v:nil;
}
static int sbMirror(unsigned panel,unsigned master){
    CGDisplayConfigRef c=NULL;
    CGError err=CGBeginDisplayConfiguration(&c);if(err)return err;
    err=CGConfigureDisplayMirrorOfDisplay(c,panel,master);
    if(err){CGCancelDisplayConfiguration(c);return err;}
    return CGCompleteDisplayConfiguration(c,kCGConfigureForSession);
}

// Only take over layout when the built-in panel is the sole physical display.
static BOOL bookLayout(unsigned panel,unsigned extra){
    unsigned a[8],n=0;
    if(CGGetOnlineDisplayList(8,a,&n)||!n||n>2)return NO;
    for(unsigned i=0;i<n;i++)if(a[i]!=panel&&a[i]!=extra)return NO;
    return YES;
}
