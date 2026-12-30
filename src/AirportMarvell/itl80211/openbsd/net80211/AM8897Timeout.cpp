//
//  AM8897Timeout.cpp
//  AppleIntelWifiAdapter
//
//  Created by 钟先耀 on 2020/1/30.
//  Copyright © 2020 钟先耀. All rights reserved.
//

/*
* Copyright (C) 2020  钟先耀
*
* This program is free software; you can redistribute it and/or modify
* it under the terms of the GNU General Public License as published by
* the Free Software Foundation; either version 2 of the License, or
* (at your option) any later version.
*
* This program is distributed in the hope that it will be useful,
* but WITHOUT ANY WARRANTY; without even the implied warranty of
* MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
* GNU General Public License for more details.
*/

#include <sys/AM8897Timeout.hpp>

void AM8897Timeout::timeoutOccurred(OSObject* owner, IOTimerEventSource* timer)
{
//    IOLog("itlwm %s\n", __FUNCTION__);
    if (owner == NULL) {
        IOLog("itlwm tm owner == NULL!!!\n");
    }
    AM8897Timeout *tm = OSDynamicCast(AM8897Timeout, owner);
    if (tm == NULL) {
        IOLog("itlwm tm == NULL!!!\n");
        return;
    }
    //callback
    tm->isPending = false;
    tm->to_func(tm->to_arg);
}

IOReturn AM8897Timeout::timeout_add_msec(OSObject *target, void *arg0, void *arg1, void *arg2, void *arg3)
{
    IOWorkLoop *wl = (IOWorkLoop*)arg1;
    int msecs = *(int*)arg2;
    AM8897Timeout **ccto = (AM8897Timeout **)arg0;
    
    if (ccto == NULL || *ccto == NULL) {
        return kIOReturnError;
    }
    AM8897Timeout *cto = *ccto;
    if (cto->tm == NULL) {
        cto->tm = IOTimerEventSource::timerEventSource(cto, &AM8897Timeout::timeoutOccurred);
        if (cto->tm == NULL) {
            return kIOReturnError;
        }
        cto->tm->enable();
        wl->addEventSource(cto->tm);
    }
    cto->tm->setTimeoutMS(msecs);
    cto->isPending = true;
    return kIOReturnSuccess;
}

IOReturn AM8897Timeout::timeout_del(OSObject *target, void *arg0, void *arg1, void *arg2, void *arg3)
{
    AM8897Timeout **ccto = (AM8897Timeout **)arg0;
    if (ccto == NULL || *ccto == NULL) {
        return kIOReturnSuccess;
    }
    AM8897Timeout *cto = *ccto;
    if (cto->tm == NULL || !cto->isPending) {
        return kIOReturnSuccess;
    }
    cto->tm->cancelTimeout();
    cto->isPending = false;
    return kIOReturnSuccess;
}

IOReturn AM8897Timeout::timeout_free(OSObject *target, void *arg0, void *arg1, void *arg2, void *arg3)
{
    AM8897Timeout **cto = (AM8897Timeout **)arg0;
    IOWorkLoop *wl = (IOWorkLoop*)arg1;
    if (cto == NULL || *cto == NULL) {
        return kIOReturnSuccess;
    }
    AM8897Timeout *tm = *cto;
    if (tm->tm != NULL) {
        wl->removeEventSource(tm->tm);
        tm->tm->release();
        tm->tm = NULL;
    }
    tm->release();
    *cto = NULL;
    return kIOReturnSuccess;
}

typedef void (*callback)(void *);

IOReturn AM8897Timeout::timeout_set(OSObject *target, void *arg0, void *arg1, void *arg2, void *arg3)
{
    AM8897Timeout *tm;
    AM8897Timeout **cto = (AM8897Timeout **)arg0;
    if (cto == NULL) {
        return kIOReturnError;
    }
    if ((*cto) == NULL) {
        *cto = new AM8897Timeout;
    }
    tm = *cto;
    tm->isPending = false;
    tm->to_func = (callback)arg1;
    tm->to_arg = arg2;
    return kIOReturnSuccess;
}

IOReturn AM8897Timeout::timeout_pending(OSObject *target, void *arg0, void *arg1, void *arg2, void *arg3)
{
    AM8897Timeout **cto = (AM8897Timeout **)arg0;
    AM8897Timeout *tm;
    if (cto == NULL) {
        return kIOReturnError;
    }
    tm = *cto;
    if (tm != NULL && tm->isPending) {
        return kIOReturnSuccess;
    }
    return kIOReturnError;
}
