#import <Foundation/Foundation.h>
#import <IOKit/IOKitLib.h>
#import <IOKit/pwr_mgt/IOPMLib.h>
#import <IOKit/pwr_mgt/IOPMLibDefs.h>
#include <unistd.h>
#include <stdio.h>

// Test21. No HID capture, shell commands or network access. Reads only the
// dedicated button service, display, battery and power management properties.
static io_service_t keys, display, root, battery;
static int lastAC = -1;
static uint32_t releaseCount;
static BOOL dark, skipRelease;
static NSTimeInterval guardUntil;
static NSTimer *timer;
static NSTimeInterval now(void) { return NSProcessInfo.processInfo.systemUptime; }
static id prop(io_service_t s, NSString *name) {
    return CFBridgingRelease(IORegistryEntryCreateCFProperty(s, (__bridge CFStringRef)name,
                                                            kCFAllocatorDefault, 0));
}
static uint32_t releases(void) { return [prop(keys, @"SB1PowerRelease") unsignedIntValue]; }
static NSInteger brightnessState(void) {
    NSNumber *state = [prop(display, @"IOPowerManagement") objectForKey:@"CurrentPowerState"];
    return state ? state.integerValue : -1;
}
static void note(const char *s) {
    fprintf(stderr, "%.3f %s (release=%u, display=%ld)\n", now(), s, releases(), (long)brightnessState());
}
static BOOL openLid(void) {
    return ![prop(root, @"AppleClamshellState") boolValue];
}
static int adapter(void) {
    if (!battery) battery = IOServiceGetMatchingService(0, IOServiceMatching("AppleSmartBattery"));
    if (!battery) return -1;
    NSNumber *v = prop(battery, @"ExternalConnected");
    if (v) return v.boolValue ? 1 : 0;
    IOObjectRelease(battery);
    battery = 0;
    return -1;
}
static void wakePanel(void) {
    if (!openLid() || brightnessState() > 2) return;
    IOReturn r = IORegistryEntrySetCFProperty(display, CFSTR("IORequestIdle"), kCFBooleanFalse);
    if (r) fprintf(stderr, "display wake error %#x\n", r);
    else note("display wake requested");
}
static void blankPanel(void) {
    // Let the hardware release settle, then accept new input after 250 ms.
    IOReturn r = IORegistryEntrySetCFProperty(display, CFSTR("IORequestIdle"), (__bridge CFNumberRef)@250);
    if (r) { fprintf(stderr, "display sleep error %#x\n", r); return; }
    // On Intel, a temporary DisplayWake can pin the root domain's demand at
    // state 4. Relinquish that demand on this button press only. Do not take
    // an assertion, modify another process, or call system sleep.
    io_connect_t pm = IOPMFindPowerManagement(0);
    if (pm) {
        uint64_t off = 0;
        r = IOConnectCallScalarMethod(pm, kPMSetDisplayPowerOn, &off, 1, NULL, NULL);
        IOServiceClose(pm);
        if (r) fprintf(stderr, "display hold release error %#x\n", r);
    } else fprintf(stderr, "power connection unavailable\n");
    note("display-only off");
}
static void sample(void);
static void track(BOOL off) {
    [timer invalidate];
    dark = off;
    releaseCount = releases();
    skipRelease = ([prop(keys, @"SB1Held") unsignedIntValue] & 4) != 0;
    guardUntil = now() + 0.32;
    // GUI notifications are not reliable at the lock screen. Observe the
    // display power state first, before attributing any button release.
    timer = [NSTimer scheduledTimerWithTimeInterval:off ? 0.32 : 0.13 repeats:YES
                     block:^(NSTimer *t){ @autoreleasepool { sample(); } }];
    timer.tolerance = off ? 0.06 : 0.025;
    note(off ? "asleep-display" : "awake-display");
}
static void sample(void) {
    NSInteger state = brightnessState();
    if (state < 0) return;
    int ac = adapter();
    BOOL changed = ac >= 0 && lastAC >= 0 && ac != lastAC;
    if (ac >= 0) lastAC = ac;
    if (changed) {
        note(ac ? "AC attached" : "AC disconnected");
        if (state < 3 && [prop(root, @"SleepDisabled") boolValue]) {
            wakePanel();
            track(brightnessState() < 3);
            return;
        }
    }
    if ((state < 3) != dark) { track(state < 3); return; }
    uint32_t count = releases();
    if (count == releaseCount) return;
    uint32_t delta = count - releaseCount;
    releaseCount = count;
    if (dark) {
        if ([prop(root, @"SleepDisabled") boolValue]) wakePanel();
        return;
    }
    BOOL fromWake = skipRelease;
    skipRelease = NO;
    if (fromWake || delta != 1 || now() < guardUntil ||
        ![prop(root, @"SleepDisabled") boolValue] ||
        !openLid()) {
        note("ignored");
        return;
    }
    // Wait for HID processing to settle so release cannot undo display sleep.
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 85*NSEC_PER_MSEC),dispatch_get_main_queue(),^{
        if (dark || now() < guardUntil || count != releases() || brightnessState() < 3 ||
            ([prop(keys, @"SB1Held") unsignedIntValue] & 4)) return;
        guardUntil = now() + 0.8;
        blankPanel();
    });
}
int main(int argc, char **argv) {
    @autoreleasepool {
        keys = IOServiceGetMatchingService(kIOMasterPortDefault, IOServiceMatching("SB1TabletButtons"));
        display = IOServiceGetMatchingService(kIOMasterPortDefault, IOServiceMatching("IODisplayWrangler"));
        root = IOServiceGetMatchingService(kIOMasterPortDefault, IOServiceMatching("IOPMrootDomain"));
        if (!keys || !display || !root || brightnessState() < 0) return 2;
        lastAC = adapter();
        if (argc == 2 && !strcmp(argv[1],"--check")) {
            printf("driver=%s powerReleases=%u display=%ld sleepDisabled=%d AC=%d\n",
                [prop(keys,@"SB1VolumeBuild") UTF8String], releases(), (long)brightnessState(),
                [prop(root,@"SleepDisabled") boolValue], lastAC);
            return 0;
        }
        if (getuid() != 0 || argc != 1) return 3;
        track(brightnessState() < 3);
        [[NSRunLoop currentRunLoop] run];
    }
    return 0;
}
