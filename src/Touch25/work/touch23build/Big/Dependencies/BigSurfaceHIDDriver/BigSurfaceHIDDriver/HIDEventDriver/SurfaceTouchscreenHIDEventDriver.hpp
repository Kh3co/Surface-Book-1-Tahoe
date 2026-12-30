//
//  VoodooI2CTouchscreenHIDEventDriver.hpp
//  VoodooI2CHID
//
//  Created by blankmac on 9/30/17.
//  Copyright © 2017 Alexandre Daoud. All rights reserved.
//

#ifndef SurfaceTouchscreenHIDEventDriver_hpp
#define SurfaceTouchscreenHIDEventDriver_hpp

#include "VoodooI2CMultitouchHIDEventDriver.hpp"
#include "SB1Gesture.hpp"

class EXPORT SurfaceTouchscreenHIDEventDriver : public VoodooI2CMultitouchHIDEventDriver {
    OSDeclareDefaultStructors(SurfaceTouchscreenHIDEventDriver);
    
 public:
    void forwardReport(VoodooI2CMultitouchEvent event, AbsoluteTime timestamp) override;
    bool handleStart(IOService* provider) override;
    void handleStop(IOService* provider) override;

 private:
    SB1Gesture gesture;
    UInt32 sbEpoch = 0;
    UInt32 taps=0, drags=0, rights=0, pairs=0;
};
#endif
