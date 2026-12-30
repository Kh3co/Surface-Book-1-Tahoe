#import <Foundation/Foundation.h>
#import <IOKit/IOKitLib.h>
#include <math.h>

// Slots 0..3 remain the unmodified ACPI metrics. The Test18 SSDT appends
// a format tag, then two sets of eight metric values from the very same poll.
typedef struct {
    BOOL present, valid;
    int flags, rate, now, mv, full, design, cycles;
} Pack;
typedef struct {
    Pack screen, base;
    BOOL extended, external, charging;
    int total;
} Reading;
static int integer(id value, int limit) {
    if (![value isKindOfClass:NSNumber.class]) return -1;
    long long n=[value longLongValue];
    return n>=0 && n<=limit ? (int)n : -1;
}
static Pack decode(NSArray *a, int i) {
    int sta=integer(a[i],255);
    Pack b={ .present=sta>=0 && (sta & 0x11)==0x11 };
    if (!b.present) return b;
    b.flags=integer(a[i+1],7);
    b.rate=integer(a[i+2],150000);
    b.now=integer(a[i+3],200000);
    b.mv=integer(a[i+4],30000);
    b.full=integer(a[i+5],200000);
    b.design=integer(a[i+6],200000);
    b.cycles=integer(a[i+7],65534);
    b.valid=b.full>0 && b.now>=0 && b.now<=b.full*1.2;
    return b;
}
static int percent(int now,int full) {
    if (now<0 || full<=0) return -1;
    return MIN(100,(int)lround(100.0*now/full));
}
static int level(Pack b) { return b.valid ? percent(b.now,b.full) : -1; }
static BOOL charging(Pack b) { return b.valid && b.flags>=0 && (b.flags & 3)==2; }
static Reading parse(NSArray *a, BOOL ac, BOOL aggregateCharging, int fallback) {
    Reading r={.total=fallback,.external=ac,.charging=aggregateCharging};
    if (![a isKindOfClass:NSArray.class] || a.count<21 || integer(a[4],INT_MAX)!=0x53423101)
        return r;
    r.extended=YES;
    r.screen=decode(a,5); r.base=decode(a,13);
    if (r.screen.valid && (!r.base.present || r.base.valid)) {
        r.total=percent(r.screen.now+r.base.now, r.screen.full+r.base.full);
        r.charging=charging(r.screen)||charging(r.base);
    }
    return r;
}
static id valueFor(io_service_t service, CFStringRef key) {
    return service ? CFBridgingRelease(IORegistryEntryCreateCFProperty(service,key,kCFAllocatorDefault,0)) : nil;
}
static Reading readPower(void) {
    io_service_t manager=IOServiceGetMatchingService(kIOMasterPortDefault, IOServiceMatching("AppleSmartBatteryManager"));
    NSArray *data=valueFor(manager,CFSTR("Battery Status"));
    if (manager) IOObjectRelease(manager);
    io_service_t battery=IOServiceGetMatchingService(kIOMasterPortDefault, IOServiceMatching("AppleSmartBattery"));
    int now=integer(valueFor(battery,CFSTR("CurrentCapacity")),200000);
    int full=integer(valueFor(battery,CFSTR("MaxCapacity")),200000);
    BOOL ac=[valueFor(battery,CFSTR("ExternalConnected")) boolValue];
    BOOL isCharging=[valueFor(battery,CFSTR("IsCharging")) boolValue];
    if (battery) IOObjectRelease(battery);
    return parse(data,ac,isCharging,percent(now,full));
}
static NSString *pct(int n) {
    return n<0 ? @"—" : [NSString stringWithFormat:@"%d%%",n];
}
static NSString *state(Pack b) {
    if (!b.present) return @"未连接";
    if (!b.valid || b.flags<0) return @"正在读取";
    if ((b.flags&3)==3) return @"状态切换中";
    if (b.flags&4) return @"电量极低";
    if (charging(b)) return @"充电中";
    if (b.flags&1) return @"供电中";
    return level(b)==100 ? @"已充满" : @"待机";
}
static NSString *summary(Reading r) {
    if (!r.extended) return [@"系统总电量 " stringByAppendingString:pct(r.total)];
    NSString *s=[NSString stringWithFormat:@"屏幕 %@ · %@",pct(level(r.screen)),state(r.screen)];
    if (r.base.present)
        s=[s stringByAppendingFormat:@"\n底座 %@ · %@",pct(level(r.base)),state(r.base)];
    return s;
}
