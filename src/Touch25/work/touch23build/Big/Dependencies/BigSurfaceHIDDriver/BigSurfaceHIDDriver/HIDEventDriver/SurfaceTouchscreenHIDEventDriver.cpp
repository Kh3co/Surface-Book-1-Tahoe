//
//  VoodooI2CTouchscreenHIDEventDriver.cpp
//  VoodooI2CHID
//
//  Created by blankmac on 9/30/17.
//  Copyright © 2017 Alexandre Daoud. All rights reserved.
//

#include "SurfaceTouchscreenHIDEventDriver.hpp"

#define super VoodooI2CMultitouchHIDEventDriver
OSDefineMetaClassAndStructors(SurfaceTouchscreenHIDEventDriver, VoodooI2CMultitouchHIDEventDriver);

void SurfaceTouchscreenHIDEventDriver::forwardReport(VoodooI2CMultitouchEvent event, AbsoluteTime timestamp) {
    if (!event.transducers || !hid_device) return;
    // Fixed landscape panel. The IPTS profile sets Y orientation.
    // Never traverse the display registry or use an IOFramebuffer in the input path.
    unsigned n=0, firstID=0;
    IOFixed x=0,y=0;
    for (unsigned i=0; i<event.transducers->getCount(); ++i) {
        auto t=OSDynamicCast(VoodooI2CDigitiserTransducer,event.transducers->getObject(i));
        if (!t || t->type!=kDigitiserTransducerFinger || !t->tip_switch.value() ||
            !t->logical_max_x || !t->logical_max_y) continue;
        if (!n) {
            firstID=t->secondary_id;
            x=(static_cast<UInt64>(t->coordinates.x.value())*65535)/t->logical_max_x;
            y=(static_cast<UInt64>(t->coordinates.y.value())*65535)/t->logical_max_y;
        }
        ++n;
    }
    OSObject *seq=hid_device->copyProperty("SB1TouchEpoch");
    OSNumber *number=OSDynamicCast(OSNumber,seq);
    UInt32 epoch=number ? number->unsigned32BitValue() : 0;
    OSSafeReleaseNULL(seq);
    bool cancel=epoch!=sbEpoch;
    sbEpoch=epoch;
    UInt64 ns=0;
    absolutetime_to_nanoseconds(timestamp,&ns);
    bool wasPending=gesture.phase==SB1Gesture::Pending;
    auto send=[&](SB1Gesture::Action action,int posX,int posY,unsigned finger) {
        if (action==SB1Gesture::Multi || action==SB1Gesture::EndMulti) {
            if (multitouch_interface) {
                VoodooI2CMultitouchEvent frame=event;
                if (action==SB1Gesture::EndMulti) frame.contact_count=0;
                else if (frame.contact_count>10) frame.contact_count=10;
                multitouch_interface->handleInterruptReport(frame,timestamp);
            }
            return;
        }
        if (action==SB1Gesture::BeginMulti) setProperty("SB1Multi",++pairs,32);
        if (action==SB1Gesture::LeftDown && wasPending) {
            if (n) setProperty("SB1Drag",++drags,32);
            else setProperty("SB1Tap",++taps,32);
            wasPending=false;
        }
        if (action==SB1Gesture::RightDown) setProperty("SB1Right",++rights,32);
        UInt32 buttons=action==SB1Gesture::LeftDown ? 1 : action==SB1Gesture::RightDown ? 2 : 0;
        AbsoluteTime when;
        clock_get_uptime(&when);
        dispatchDigitizerEventWithTiltOrientation(when,finger,kDigitiserTransducerFinger,1,buttons,posX,posY);
    };
    gesture.input(n,x,y,firstID,ns/1000000,cancel,send);
}

bool SurfaceTouchscreenHIDEventDriver::handleStart(IOService* provider) {
    if (!super::handleStart(provider)) return false;
    setProperty("SB1Gestures","Test25");
    return true;
}
void SurfaceTouchscreenHIDEventDriver::handleStop(IOService* provider) {
    super::handleStop(provider);
}
