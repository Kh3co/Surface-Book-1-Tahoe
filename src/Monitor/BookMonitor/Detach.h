#import <IOKit/hid/IOHIDDevice.h>

// Use only the first generation iGPU Book's internal SAM and verified Test19 transport.
static io_service_t findSAM(void) {
    io_iterator_t list=0;
    if (IOServiceGetMatchingServices(kIOMasterPortDefault,IOServiceMatching("VoodooI2CHIDDevice"),&list)) return 0;
    io_service_t found=0, it;
    while ((it=IOIteratorNext(list))) {
        NSDictionary *hid=valueFor(it,CFSTR("HIDDescriptor"));
        io_registry_entry_t parent=0;
        char name[128]={};
        if (!IORegistryEntryGetParentEntry(it,kIOServicePlane,&parent)) {
            IORegistryEntryGetName(parent,name);
            IOObjectRelease(parent);
        }
        if (!strcmp(name,"SAM") && [valueFor(it,CFSTR("SB1DTXVersion")) isEqual:@1] &&
            [valueFor(it,CFSTR("Transport")) isEqual:@"I2C"] && [hid isKindOfClass:NSDictionary.class] &&
            [hid[@"VendorID"] isEqual:@0x045e] && [hid[@"ProductID"] isEqual:@0x0914] &&
            [hid[@"CommandRegister"] isEqual:@5] && [hid[@"DataRegister"] isEqual:@6] &&
            [hid[@"ReportDescLength"] isEqual:@1611]) {
            if(found) {IOObjectRelease(it);IOObjectRelease(found);found=0;break;}
            found=it;
        } else IOObjectRelease(it);
    }
    IOObjectRelease(list);
    return found;
}
static NSImage *detachIcon(BOOL connected) {
    NSImage *im=[NSImage imageWithSize:NSMakeSize(20,22) flipped:NO drawingHandler:^BOOL(NSRect f) {
        [NSColor.blackColor setStroke];
        if(!connected) {
            // Tablet only. Keep the same bounds so the status items around it stay put.
            NSBezierPath *tablet=pill(NSMakeRect(3.75,3,12.5,16),2.55);
            tablet.lineWidth=1.5; [tablet stroke];
            [NSColor.blackColor setFill];
            [pill(NSMakeRect(7.45,4.9,5.1,1.25),0.62) fill];
            return YES;
        }
        NSBezierPath *display=pill(NSMakeRect(2.5,7.5,15,10.75),2);
        display.lineWidth=1.45; [display stroke];
        NSBezierPath *p=[NSBezierPath bezierPath];
        p.lineCapStyle=NSLineCapStyleRound;p.lineJoinStyle=NSLineJoinStyleRound;p.lineWidth=1.55;
        [p moveToPoint:NSMakePoint(7.35,12.55)];[p lineToPoint:NSMakePoint(10,15.1)];
        [p lineToPoint:NSMakePoint(12.65,12.55)];
        [p moveToPoint:NSMakePoint(10,14.65)];[p lineToPoint:NSMakePoint(10,10.25)];
        [p moveToPoint:NSMakePoint(1.25,4.05)];[p lineToPoint:NSMakePoint(18.75,4.05)];[p stroke];
        return YES;
    }];
    im.template=YES; im.accessibilityDescription=connected ? @"分离底座" : @"底座已分离"; return im;
}
typedef enum {
    LatchUnknown, LatchClosed, LatchOpen, LatchError
} LatchState;
static LatchState latchState(const uint8_t *p,CFIndex n) {
    if(n<5 || p[0]!=0x24) return LatchUnknown;
    if(p[2]!=p[3] || p[2]>1) return LatchError;
    return p[2] ? LatchOpen : LatchClosed;
}
static LatchState inspectLatch(IOHIDDeviceRef dev, BOOL verbose) {
    CFIndex n=17;
    uint8_t data[17]={0x24};
    IOReturn rc=IOHIDDeviceGetReport(dev,kIOHIDReportTypeFeature,0x24,data,&n);
    if(verbose) printf("GET rc=%08x length=%ld id=%02x status=%02x latches=%02x,%02x extra=%02x\n",rc,(long)n,data[0],data[1],data[2],data[3],data[4]);
    return rc ? LatchUnknown : latchState(data,n);
}
static IOHIDDeviceRef openSAM(void) {
    io_service_t sam=findSAM();
    if (!sam) return NULL;
    IOHIDDeviceRef dev=IOHIDDeviceCreate(kCFAllocatorDefault,sam);
    IOObjectRelease(sam);
    if(dev && IOHIDDeviceOpen(dev,0)!=kIOReturnSuccess) {CFRelease(dev);return NULL;}
    return dev;
}
static void closeSAM(IOHIDDeviceRef dev) {
    IOHIDDeviceClose(dev,0);CFRelease(dev);
}
static int probeLatch(void) {
    IOHIDDeviceRef dev=openSAM();
    if(!dev) {puts("No matching DTX HID service");return 2;}
    LatchState state=inspectLatch(dev,YES);
    closeSAM(dev);
    printf("state=%d\n",state);
    return 0;
}
// The vendor button path requests detachment. SAM owns the lock sequence and vetoes.
// No raw latch command, dGPU override, automatic retry, or command-line write path.
static IOReturn requestButton(IOHIDDeviceRef device) {
    const uint8_t frame[17]={0x24,0x08};
    return IOHIDDeviceSetReport(device,kIOHIDReportTypeFeature,frame[0],frame,sizeof(frame));
}
static void recordStatus(NSString *status) {
    NSString *path=[NSHomeDirectory() stringByAppendingPathComponent:@"Library/Caches/local.sb1.BookMonitor.last.plist"];
    [@{@"Date":NSDate.date,@"Result":status} writeToFile:path atomically:YES];
}
static NSString *performRequest(NSDate *clicked, BOOL *sent) {
    *sent=NO;
    IOHIDDeviceRef dev=openSAM();
    if(!dev) return @"无法打开分离控制器，请检查 Test19 驱动";
    // Never deliver a queued click after a sleep or a delayed open.
    if(-clicked.timeIntervalSinceNow>2.5 || clicked.timeIntervalSinceNow>0) {
        closeSAM(dev);
        return @"请求超时，请重新点击";
    }
    IOReturn rc=requestButton(dev);
    closeSAM(dev);
    if(rc) return [NSString stringWithFormat:@"请求失败（%08x），请使用实体键",rc];
    *sent=YES;
    recordStatus(@"Button request sent");
    return nil;
}
static void testDetach(void) {
    uint8_t data[17]={0};
    assert(latchState(data,17)==LatchUnknown);data[0]=0x24;
    assert(latchState(data,17)==LatchClosed);data[2]=1;
    assert(latchState(data,17)==LatchError);data[3]=1;
    assert(latchState(data,17)==LatchOpen);data[2]=data[3]=4;
    assert(latchState(data,17)==LatchError);
    puts("PASS DTX status and left/right mismatch");
}
