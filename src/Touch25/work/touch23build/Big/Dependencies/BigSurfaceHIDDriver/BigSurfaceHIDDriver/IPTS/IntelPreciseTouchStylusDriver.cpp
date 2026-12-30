//
//  IntelPreciseTouchStylusDriver.cpp
//  SurfaceTouchScreen
//
//  Created by Xavier on 2022/6/5.
//  Copyright © 2022 Xia Shangning. All rights reserved.
//

#include "IntelPreciseTouchStylusDriver.hpp"
#include "SurfaceTouchScreenDevice.hpp"

#define LOG(str, ...)    IOLog("%s::" str "\n", "IntelPreciseTouchStylusDriver", ##__VA_ARGS__)

static_assert(sizeof(IPTSDataHeader)==64 && sizeof(IPTSFeedbackCommand)==16 && sizeof(IPTSFeedbackHeader)==64,"IPTS layout");
#define IPTS_BUSY_TIMEOUT       3
#define IPTS_ACTIVE_TIMEOUT     10
#define IPTS_IDLE_TIMEOUT       50

#define super IOService
OSDefineMetaClassAndStructors(IntelPreciseTouchStylusDriver, IOService)

IOService* IntelPreciseTouchStylusDriver::probe(IOService* provider, SInt32* score) {
    if (!super::probe(provider, score))
        return nullptr;

    api = OSDynamicCast(SurfaceManagementEngineClient, provider);
    if (!api)
        return nullptr;

    return this;
}

bool IntelPreciseTouchStylusDriver::start(IOService *provider) {
    if (!super::start(provider))
        return false;
    
    work_loop = IOWorkLoop::workLoop();
    if (!work_loop) {
        LOG("Failed to create work loop");
        return false;
    }
    
    command_gate = IOCommandGate::commandGate(this);
    if (!command_gate) {
        LOG("Failed to create command gate");
        goto exit;
    }
    work_loop->addEventSource(command_gate);
    
    wait_input = OSMemberFunctionCast(IOCommandGate::Action, this, &IntelPreciseTouchStylusDriver::waitInputGated);
    handle_report = OSMemberFunctionCast(IOCommandGate::Action, this, &IntelPreciseTouchStylusDriver::handleHIDReportGated);
    report_interrupt = IOInterruptEventSource::interruptEventSource(this, OSMemberFunctionCast(IOInterruptEventAction, this, &IntelPreciseTouchStylusDriver::handleInterruptReport));
    if (!report_interrupt) {
        LOG("Failed to create report interrupt!");
        goto exit;
    }
    work_loop->addEventSource(report_interrupt);
    status_interrupt = IOInterruptEventSource::interruptEventSource(this, OSMemberFunctionCast(IOInterruptEventAction, this, &IntelPreciseTouchStylusDriver::handleInterruptStatus));
    if (!status_interrupt) {
        LOG("Failed to create status interrupt!");
        goto exit;
    }
    work_loop->addEventSource(status_interrupt);
    
    timer = IOTimerEventSource::timerEventSource(this, OSMemberFunctionCast(IOTimerEventSource::Action, this, &IntelPreciseTouchStylusDriver::pollTouchData));
    if (!timer) {
        LOG("Failed to create timer");
        goto exit;
    }
    work_loop->addEventSource(timer);
    
    // Publishing touch screen device
    touch_screen = OSTypeAlloc(SurfaceTouchScreenDevice);
    if (!touch_screen || !touch_screen->init() || !touch_screen->attach(this)) {
        LOG("Failed to init Surface Touch Screen device");
        goto exit;
    }
    
    report_to_send = IOBufferMemoryDescriptor::withCapacity(sizeof(IPTSHIDReport), kIODirectionNone);
    if (!report_to_send) {
        LOG("Failed to create report buffer");
        goto exit;
    }
    
    if (api->registerMessageHandler(this, OSMemberFunctionCast(SurfaceManagementEngineClient::MessageHandler, this, &IntelPreciseTouchStylusDriver::handleMessage)) != kIOReturnSuccess) {
        LOG("Failed to register receive handler");
        goto exit;
    }
    
    if (startDevice() != kIOReturnSuccess) {
        LOG("Failed to start IPTS device!");
        goto exit;
    }
    
    PMinit();
    api->joinPMtree(this);
    registerPowerDriver(this, MyIOPMPowerStates, kIOPMNumberPowerStates);
    
    setProperty("SB1TouchBuild", "Test25");
    registerService();
    return true;
exit:
    releaseResources();
    return false;
}

void IntelPreciseTouchStylusDriver::stop(IOService *provider) {
    stopDevice();
    // Wait at most 500ms for device to stop
    for (int i = 0; i < 20; i++) {
        if (state == IPTSDeviceStateStopped)
            break;
        IOSleep(25);
    }
    PMstop();
    releaseResources();
    super::stop(provider);
}

IOReturn IntelPreciseTouchStylusDriver::setPowerState(unsigned long whichState, IOService *whatDevice) {
    if (whatDevice != this)
        return kIOReturnInvalid;
    if (whichState == 0) {
        if (awake) {
            awake = false;
            stopDevice();
            // Wait at most 500ms for device to stop
            for (int i = 0; i < 20; i++) {
                if (state == IPTSDeviceStateStopped)
                    break;
                IOSleep(25);
            }
            current_doorbell = 0;
            LOG("Going to sleep");
        }
    } else {
        if (!awake) {
            command_gate->commandWakeup(&wait);
            IOReturn ret = kIOReturnSuccess;
            for (int i = 0; i < 3; i++) {
                IOSleep(100);
                ret = startDevice();
                if (ret != kIOReturnNoDevice || i == 2)
                    break;
                IOSleep(400);
            }
            if (ret != kIOReturnSuccess)
                LOG("Failed to restart IPTS device from sleep!");
            awake = true;
            LOG("Woke up");
        }
    }
    return kIOPMAckImplied;
}

void IntelPreciseTouchStylusDriver::releaseResources() {
    api->unregisterMessageHandler(this);
    if (timer) {
        timer->cancelTimeout();
        timer->disable();
        work_loop->removeEventSource(timer);
        OSSafeReleaseNULL(timer);
    }
    if (status_interrupt) {
        status_interrupt->disable();
        work_loop->removeEventSource(status_interrupt);
        OSSafeReleaseNULL(status_interrupt);
    }
    if (report_interrupt) {
        report_interrupt->disable();
        work_loop->removeEventSource(report_interrupt);
        OSSafeReleaseNULL(report_interrupt);
    }
    if (command_gate) {
        command_gate->disable();
        work_loop->removeEventSource(command_gate);
        OSSafeReleaseNULL(command_gate);
    }
    OSSafeReleaseNULL(work_loop);
    OSSafeReleaseNULL(sbScreen);
    
    if (touch_screen) {
        touch_screen->stop(this);
        touch_screen->detach(this);
        OSSafeReleaseNULL(touch_screen);
    }
}

IOBufferMemoryDescriptor *IntelPreciseTouchStylusDriver::getReceiveBuffer() {
    if (input_buffer) {
        input_buffer->retain();
        return input_buffer;
    } else
        return nullptr;
}

IOReturn IntelPreciseTouchStylusDriver::getDeviceInfo(IPTSDeviceInfo *info) {
    info->vendor_id = touch_screen->vendor_id;
    info->product_id = touch_screen->device_id;
    info->max_contacts = touch_screen->max_contacts;
    
    if (touch_screen->version > 1) {    // newer devices
        UInt8 buffer[IPTS_DEVICE_METADATA_REPORT_SIZE+1] = {0};
        IOReturn ret = sendGetFeatureRequest(IPTS_DEVICE_METADATA_REPORT_ID, buffer, sizeof(buffer));
        if (ret != kIOReturnSuccess) {
            LOG("Failed to get device metadata");
            return ret;
        }
        IPTSHIDHeader *header = reinterpret_cast<IPTSHIDHeader *>(buffer+1);
        if (header->type != IPTS_HID_FRAME_TYPE_HID) {
            LOG("Unexpected response type for metadata report");
            return kIOReturnInvalid;
        }
        IPTSHIDHeader *frame = reinterpret_cast<IPTSHIDHeader *>(header->data);
        if (frame->type != IPTS_HID_FRAME_TYPE_METADATA) {
            LOG("Unexpected frame type for metadata report");
            return kIOReturnInvalid;
        }
        UInt16 size = sizeof(info->meta_data);
        if (frame->size - sizeof(frame) < size) {
            LOG("Warning, metadata size mismatch, need %hu received %lu", size, frame->size - sizeof(frame));
            size = frame->size - sizeof(frame);
        }
        memcpy(&info->meta_data, frame->data, size);
        return kIOReturnSuccess;
    }
    info->meta_data.size.rows = -1; // to indicate that this device does not support metadata feature
    return kIOReturnSuccess;
}

IOReturn IntelPreciseTouchStylusDriver::waitInputGated(UInt64 *size) {
    IOReturn ret = command_gate->commandSleep(&wait);
    
    if (ret != THREAD_AWAKENED)
        return kIOReturnError;
    
    if (!awake)
        *size = -1;
    else {
        *size = input_size;
        daemon_handled = true;
    }
    return kIOReturnSuccess;
}

IOReturn IntelPreciseTouchStylusDriver::waitInput(UInt64 *size) {
    if (!daemon_handled) {
        *size = input_size;
        daemon_handled = true;
        return kIOReturnSuccess;
    } else
        return command_gate->runAction(wait_input, size);
}

void IntelPreciseTouchStylusDriver::enterMultitouch() {
    LOG("Multitouch processing daemon attached, enabling multitouch...");
    multitouch = true;
    setProperty("SB1Daemon",kOSBooleanTrue);
    status_interrupt->interruptOccurred(nullptr, this, 0);
}

void IntelPreciseTouchStylusDriver::exitMultitouch() {
    LOG("Returning to single touch...");
    multitouch = false;
    setProperty("SB1Daemon",kOSBooleanFalse);
    status_interrupt->interruptOccurred(nullptr, this, 0);
}

void IntelPreciseTouchStylusDriver::processingStarted() {
    daemon_processing = true;
}

void IntelPreciseTouchStylusDriver::processingEnded() {
    daemon_processing = false;
}

// This work loop is common to the embedded single-touch reports and the
// daemon's multitouch reports. Do not post HID input while the panel is dark.
bool IntelPreciseTouchStylusDriver::sbPanelAwake() {
    if (sbScreen && sbScreen->isInactive()) OSSafeReleaseNULL(sbScreen);
    if (!sbScreen) {
        OSDictionary *match = serviceMatching("IODisplayWrangler");
        if (match) {
            sbScreen = copyMatchingService(match);
            match->release();
        }
    }
    return sbScreen && sbScreen->getPowerState() >= 3;
}

void IntelPreciseTouchStylusDriver::sbCleanupContact() {
    if (!sbCancel || !sbPanelAwake()) return;
    IPTSHIDReport empty = {};
    empty.report_id = IPTS_TOUCH_REPORT_ID;
    auto buffer = IOBufferMemoryDescriptor::withBytes(&empty, sizeof(empty), kIODirectionNone);
    if (!buffer) return;
    touch_screen->setProperty("SB1TouchEpoch", ++sbEpoch, 32);
    sbCancel = false;
    touch_screen->handleReport(buffer);
    buffer->release();
}

void IntelPreciseTouchStylusDriver::handleInterruptReport(IOInterruptEventSource *sender, int count) {
    if (sent) return;
    sent = true;
    const auto *data = static_cast<const IPTSHIDReport *>(report_to_send->getBytesNoCopy());
    if (!data || !touch_screen || !touch_screen_started) return;
    const bool finger = data->report_id == IPTS_TOUCH_REPORT_ID;
    bool down = false;
    if (finger) {
        if (report_to_send->getLength() < sizeof(IPTSTouchHIDReport)+1 ||
            data->report.touch.contact_num > IPTS_TOUCH_SCREEN_FINGER_CNT) return;
        for (unsigned i=0; i<data->report.touch.contact_num; ++i)
            down |= data->report.touch.fingers[i].touch;
    }
    if (finger && down && !sbActive && !sbQuarantine)
        setProperty("SB1Contact",++sbTips,32);
    if (!sbPanelAwake()) {
        if (finger) {
            if (down && !sbQuarantine)
                setProperty("SB1Blocked", ++sbBlocked, 32);
            sbQuarantine = down;
            if (sbActive) { sbCancel = true; sbActive = false; }
        }
        return;
    }
    sbCleanupContact();
    if (finger) {
        if (sbQuarantine) {
            if (!down) sbQuarantine = false;
            return;
        }
        if (!down && !sbActive) return;
        sbActive = down;
    }
    touch_screen->handleReport(report_to_send);
}

void IntelPreciseTouchStylusDriver::handleInterruptStatus(IOInterruptEventSource *sender, int count) {
    // Book 1 uses the EDS1 polling mode for raw heatmaps. The HID
    // feature for selecting multitouch is only for newer HID controllers.
    if (!sbEds1 && state==IPTSDeviceStateStarted && tx_buffer.vaddr)
        sendSetFeatureReport(IPTS_DEVICE_MODE_REPORT_ID, multitouch);
}

IOReturn IntelPreciseTouchStylusDriver::handleHIDReportGated(IPTSHIDReport *report) {
    if (state!=IPTSDeviceStateStarted) return kIOReturnNotReady;
    if ((++sbReports & 63)==1) setProperty("SB1Reports",sbReports,32);
    UInt32 report_size = 0;
    switch (report->report_id) {
        case IPTS_TOUCH_REPORT_ID:
            report_size = sizeof(IPTSTouchHIDReport)+1;
            break;
        case IPTS_STYLUS_REPORT_ID:
            report_size = sizeof(IPTSStylusHIDReport)+1;
            break;
        default:
            LOG("Unknown report received! report id: 0x%x", report->report_id);
            return kIOReturnInvalid;
    }
    report_to_send->setLength(report_size);
    report_to_send->writeBytes(0, report, report_size);
    sent = false;
    report_interrupt->interruptOccurred(nullptr, this, 0);
    return kIOReturnSuccess;
}

void IntelPreciseTouchStylusDriver::handleHIDReport(const IPTSHIDReport *report) {
    command_gate->runAction(handle_report, const_cast<IPTSHIDReport *>(report));
}

void IntelPreciseTouchStylusDriver::pollTouchData(IOTimerEventSource *sender) {
    if (sbRetry) {
        sbRetry=false;
        if (awake && state==IPTSDeviceStateStopped && startDevice()!=kIOReturnSuccess) {
            state=IPTSDeviceStateStopped;
            sbScheduleRetry();
        }
        return;
    }
    if (!awake || state!=IPTSDeviceStateStarted || !doorbell_buffer.vaddr) return;
    if (sbActive && !sbPanelAwake()) {
        sbActive=false;
        sbCancel=true;
        sbQuarantine=true;
    }
    if (sbCancel) sbCleanupContact();
    UInt32 doorbell;
    memcpy(&doorbell, doorbell_buffer.vaddr, sizeof(UInt32));
    
    if (doorbell == current_doorbell) {
        if (!busy) {
            timer->setTimeoutMS(IPTS_IDLE_TIMEOUT);
            return;
        }
        AbsoluteTime cur_time;
        UInt64 nsecs;
        clock_get_uptime(&cur_time);
        SUB_ABSOLUTETIME(&cur_time, &last_activate);
        absolutetime_to_nanoseconds(cur_time, &nsecs);
        if (nsecs < 500000000) // < 500ms
            timer->setTimeoutMS(IPTS_BUSY_TIMEOUT);
        else if (nsecs < 1500000000) // < 1.5s
            timer->setTimeoutMS(IPTS_ACTIVE_TIMEOUT);
        else {
            busy = false;
            timer->setTimeoutMS(IPTS_IDLE_TIMEOUT);
        }
    } else if (doorbell < current_doorbell) {  // MEI device has been reset
        LOG("MEI device has reset! Flushing buffers...");
        for (int i = 0; i < IPTS_BUFFER_NUM; i++)
            refillBuffer(i, false);     // non blocking feedback
        current_doorbell = doorbell;
        timer->setTimeoutMS(IPTS_BUSY_TIMEOUT);
    } else {
        UInt32 buffer = current_doorbell % IPTS_BUFFER_NUM;
        IPTSDataHeader *header = reinterpret_cast<IPTSDataHeader *>(rx_buffer[buffer].vaddr);
        if ((++sbFrames & 127)==1) setProperty("SB1Frames",sbFrames,32);
        if (header->size && header->size <= rx_buffer[buffer].len-sizeof(*header)) {
            switch (header->type) {
                case IPTSDataTypeFrame:
                    // fake a hid report
                    if (!daemon_processing) {
                        UInt8 *temp = reinterpret_cast<UInt8 *>(input_buffer->getBytesNoCopy());
                        IPTSHIDHeader *h = reinterpret_cast<IPTSHIDHeader *>(temp+3);
                        h->type = IPTS_HID_FRAME_TYPE_RAW;
                        h->size = header->size + sizeof(IPTSHIDHeader);
                        input_buffer->writeBytes(10, header->data, header->size);
                        input_size = 10 + header->size;
                        daemon_handled = false;
                        command_gate->commandWakeup(&wait);
                    }
                    break;
                case IPTSDataTypeHID:
                    if (header->data[0] == IPTS_SINGLETOUCH_REPORT_ID) {
                        // directly handle the single touch report
                        report_to_send->setLength(sizeof(IPTSTouchHIDReport)+1);
                        IPTSHIDReport *buffer = reinterpret_cast<IPTSHIDReport *>(report_to_send->getBytesNoCopy());
                        memset(buffer, 0, report_to_send->getLength());
                        report_to_send->writeBytes(0, header->data, header->size);
                        buffer->report.touch.contact_num = buffer->report.touch.fingers[0].touch;
                        sent = false;
                        report_interrupt->interruptOccurred(nullptr, this, 0);
                    } else if (IPTS_HID_REPORT_IS_TOUCH(header->data[0])) {
                        // call userspace daemon to process multitouch heatmap & stylus data
                        if (!daemon_processing) {    // if the userspace daemon has finished processing
                            input_buffer->writeBytes(0, header->data, header->size);
                            input_size = header->size;
                            daemon_handled = false;
                            command_gate->commandWakeup(&wait);
                        }
                    }
                    break;
                case IPTSDataTypeGetFeatures:
                    feature_report = header->data;
                    command_gate->commandWakeup(&get_feature);
                    break;
                default:
                    LOG("Got data with type %d", header->type);
                    break;
            }
        }
        
        if (refillBuffer(buffer, false) != kIOReturnSuccess)
            LOG("Failed to send feedback buffer");
        
        current_doorbell++;
        busy = true;
        clock_get_uptime(&last_activate);
        timer->setTimeoutMS(current_doorbell<doorbell ? 1 : IPTS_BUSY_TIMEOUT);
    }
}

IOReturn IntelPreciseTouchStylusDriver::sendIPTSCommand(UInt32 code, UInt8 *data, UInt16 data_len, bool blocking) {
    IPTSCommand cmd;

    memset(&cmd, 0, sizeof(IPTSCommand));
    cmd.code = code;

    if (data && data_len > 0)
        memcpy(&cmd.payload, data, data_len);

    IOReturn ret = api->sendMessage(reinterpret_cast<UInt8 *>(&cmd), sizeof(cmd.code) + data_len, blocking);
    if (ret != kIOReturnSuccess && (ret != kIOReturnNoDevice || state != IPTSDeviceStateStopping))
        LOG("Error while sending: 0x%X:%d", code, ret);
    
    return ret;
}

IOReturn IntelPreciseTouchStylusDriver::sendFeedback(UInt32 buffer, bool blocking) {
    IPTSFeedbackCommand cmd;

    memset(&cmd, 0, sizeof(IPTSFeedbackCommand));
    cmd.buffer = buffer;
    if (sbEds1 && buffer<IPTS_BUFFER_NUM && state==IPTSDeviceStateStarted &&
        rx_buffer[buffer].vaddr && feedback_buffer[buffer].vaddr) {
        auto data=static_cast<const IPTSDataHeader *>(rx_buffer[buffer].vaddr);
        auto reply=static_cast<IPTSFeedbackHeader *>(feedback_buffer[buffer].vaddr);
        // Pair each EDS1 acknowledgement with the actual transaction.
        // total_index is not the modulo-16 ring slot.
        memset(reply,0,sizeof(*reply));
        reply->buffer=data->buffer;
        reply->protocol=data->protocol;
        reply->data_type=IPTSFeedbackDataTypeVendor;
        cmd.transaction=data->transaction;
    }

    return sendIPTSCommand(IPTS_CMD_FEEDBACK, reinterpret_cast<UInt8 *>(&cmd), sizeof(IPTSFeedbackCommand), blocking);
}

IOReturn IntelPreciseTouchStylusDriver::getFeatureRequestGated(UInt8* report_id, UInt16* size) {
    feature_report = nullptr;
    memset(tx_buffer.vaddr, 0, tx_buffer.len);
    
    IPTSFeedbackHeader *feedback = reinterpret_cast<IPTSFeedbackHeader *>(tx_buffer.vaddr);
    feedback->cmd_type = IPTSFeedbackCommandTypeNone;
    feedback->data_type = IPTSFeedbackDataTypeGetFeatures;
    feedback->buffer = IPTS_TX_BUFFER;
    feedback->size = *size;
    feedback->payload[0] = *report_id;

    IOReturn ret = sendFeedback(IPTS_TX_BUFFER, false);
    if (ret != kIOReturnSuccess) {
        LOG("Failed to send get feature request");
        return ret;
    }
    
    AbsoluteTime abstime, deadline;
    nanoseconds_to_absolutetime(500 * 1000000, &abstime);   // 500ms
    clock_absolutetime_interval_to_deadline(abstime, &deadline);
    ret = command_gate->commandSleep(&get_feature, deadline, THREAD_INTERRUPTIBLE);
    if (ret == THREAD_TIMED_OUT) {
        LOG("Timeout waiting for response");
        return kIOReturnTimeout;
    }
    
    if (!feature_report)
        return kIOReturnInvalid;
    
    return kIOReturnSuccess;
}

IOReturn IntelPreciseTouchStylusDriver::sendGetFeatureRequest(UInt8 report_id, UInt8 *report, UInt16 size) {
    IOReturn ret = command_gate->runAction(OSMemberFunctionCast(IOCommandGate::Action, this, &IntelPreciseTouchStylusDriver::getFeatureRequestGated), &report_id, &size);
    if (ret != kIOReturnSuccess)
        return ret;
    
    memcpy(report, feature_report, size);
    
    return kIOReturnSuccess;
}

IOReturn IntelPreciseTouchStylusDriver::sendSetFeatureReport(UInt8 report_id, UInt8 value) {
    IPTSFeedbackHeader *feedback;
    memset(tx_buffer.vaddr, 0, tx_buffer.len);
    
    feedback = reinterpret_cast<IPTSFeedbackHeader *>(tx_buffer.vaddr);

    feedback->cmd_type = IPTSFeedbackCommandTypeNone;
    feedback->data_type = IPTSFeedbackDataTypeSetFeatures;
    feedback->buffer = IPTS_TX_BUFFER;
    feedback->size = 2;
    feedback->payload[0] = report_id;
    feedback->payload[1] = value;

    return sendFeedback(IPTS_TX_BUFFER);
}

IOReturn IntelPreciseTouchStylusDriver::refillBuffer(UInt32 buffer, bool blocking) {
//    memset(feedback_buffer[buffer].vaddr, 0, feedback_buffer[buffer].len);
//    IPTSFeedbackHeader *header = reinterpret_cast<IPTSFeedbackHeader *>(feedback_buffer[buffer].vaddr);
//    header->buffer = buffer;
    
    return sendFeedback(buffer, blocking);
}

IOReturn IntelPreciseTouchStylusDriver::startDevice() {
    if (state != IPTSDeviceStateStopped)
        return kIOReturnBusy;
    
    state = IPTSDeviceStateStarting;
    current_doorbell=0;
    busy=false;
    daemon_handled=true;
    input_size=0;
    setProperty("SB1Ready",kOSBooleanFalse);
    restart = false;
    
    return sendIPTSCommand(IPTS_CMD_GET_DEVICE_INFO, nullptr, 0);
}

void IntelPreciseTouchStylusDriver::sbScheduleRetry() {
    if (!awake || !timer || sbRetry || sbRetryCount>=6) return;
    sbRetry=true;
    setProperty("SB1Retries",++sbRetryCount,32);
    timer->enable();
    timer->setTimeoutMS(sbRetryCount==1 ? 1050 : 1500);
}

void IntelPreciseTouchStylusDriver::stopDevice() {
    sbRetry=false;
    if (state == IPTSDeviceStateStopping || state == IPTSDeviceStateStopped)
        return;
    state = IPTSDeviceStateStopping;
    
    if (mode == IPTSModeDoorbell) {
        timer->cancelTimeout();
        timer->disable();
    }
       
    if (sendFeedback(0) == kIOReturnNoDevice)
        state = IPTSDeviceStateStopped;
}

void IntelPreciseTouchStylusDriver::restartDevice() {
    if (restart)
        return;
    if (state!=IPTSDeviceStateStarted) return;
    restart = true;
    setProperty("SB1Ready",kOSBooleanFalse);
    setProperty("SB1Resets",++sbRecoveries,32);
    if (sbActive) {
        sbActive=false; sbCancel=true;
    }
    stopDevice();
}

void IntelPreciseTouchStylusDriver::handleMessage(SurfaceManagementEngineClient *sender, UInt8 *msg, UInt16 msg_len) {    
    IPTSResponse *rsp = reinterpret_cast<IPTSResponse *>(msg);
    if (msg_len<8) return;
    if (rsp->status==IPTSCommandExpectedReset || rsp->status==IPTSCommandUnexpectedReset) {
        if (rsp->code==IPTS_RSP_READY_FOR_DATA && msg_len>=14)
            setProperty("SB1ResetReason",(UInt32)rsp->payload[5],32);
    }
    if (rsp->code==IPTS_RSP_GET_DEVICE_INFO && state==IPTSDeviceStateStarting &&
        (rsp->status==IPTSCommandNoSensorFound || rsp->status==IPTSCommandNotReady)) {
        state=IPTSDeviceStateStopped;
        sbScheduleRetry();
        return;
    }
    if (isResponseError(rsp))
        return;
    
    IOReturn ret = kIOReturnSuccess;
    switch (rsp->code) {
        case IPTS_RSP_GET_DEVICE_INFO: {
            IPTSGetDeviceInfoResponse device_info;
            memcpy(&device_info, rsp->payload, sizeof(device_info));
            touch_screen->vendor_id = device_info.vendor_id;
            touch_screen->device_id = device_info.device_id;
            sbEds1=(device_info.vendor_id==0x1b96 && device_info.device_id==0x005e) || device_info.intf_eds<=1;
            setProperty("SB1EDS",(UInt32)device_info.intf_eds,32);
            touch_screen->version = sbEds1 ? 1 : device_info.intf_eds;
            touch_screen->max_contacts = device_info.max_contacts;
            
            if (allocateDMAResources(device_info.data_size, device_info.feedback_size) != kIOReturnSuccess) {
                LOG("Failed to allocate resources");
                ret = kIOReturnNoMemory;
                break;
            }
            
//            if (device_info.intf_eds > 1) {
//                IPTSGetReportDescriptorCommand get_desc;
//                memset(&get_desc, 0, sizeof(get_desc));
//                memset(report_desc_buffer.vaddr, 0, report_desc_buffer.len);
//
//                get_desc.addr_lower = report_desc_buffer.paddr & 0xffffffff;
//                get_desc.addr_upper = report_desc_buffer.paddr >> 32;
//                get_desc.padding_len = IPTS_REPORT_DESC_PADDING;
//                ret = sendIPTSCommand(IPTS_CMD_GET_REPORT_DESC, reinterpret_cast<UInt8 *>(&get_desc), sizeof(get_desc));
//                break;
//            }
            
            IPTSSetModeCommand set_mode;
            memset(&set_mode, 0, sizeof(set_mode));
            set_mode.mode = mode;
            ret = sendIPTSCommand(IPTS_CMD_SET_MODE, reinterpret_cast<UInt8 *>(&set_mode), sizeof(set_mode));
            break;
        }
//        case IPTS_RSP_GET_REPORT_DESC: {
//            IPTSDataHeader *header = reinterpret_cast<IPTSDataHeader *>(report_desc_buffer.vaddr);
//
//            if (header->type != IPTSDataTypeDescriptor) {
//                ret = kIOReturnInvalid;
//                break;
//            }
//            touch_screen->descriptor = &header->data[IPTS_REPORT_DESC_PADDING];
//            touch_screen->descriptor_size = header->size - IPTS_REPORT_DESC_PADDING;
//
//            IPTSSetModeCommand set_mode;
//            memset(&set_mode, 0, sizeof(set_mode));
//            set_mode.mode = mode;
//            ret = sendIPTSCommand(IPTS_CMD_SET_MODE, reinterpret_cast<UInt8 *>(&set_mode), sizeof(set_mode));
//            break;
//        }
        case IPTS_RSP_SET_MODE: {
            IPTSSetMemoryWindowCommand set_mem;
            memset(&set_mem, 0, sizeof(set_mem));
            for (int i = 0; i < IPTS_BUFFER_NUM; i++) {
                set_mem.data_buffer_addr_lower[i] = rx_buffer[i].paddr & 0xffffffff;
                set_mem.data_buffer_addr_upper[i] = rx_buffer[i].paddr >> 32;

                set_mem.feedback_buffer_addr_lower[i] = feedback_buffer[i].paddr & 0xffffffff;
                set_mem.feedback_buffer_addr_upper[i] = feedback_buffer[i].paddr >> 32;
            }
            set_mem.workqueue_addr_lower = workqueue_buffer.paddr & 0xffffffff;
            set_mem.workqueue_addr_upper = workqueue_buffer.paddr >> 32;

            set_mem.doorbell_addr_lower = doorbell_buffer.paddr & 0xffffffff;
            set_mem.doorbell_addr_upper = doorbell_buffer.paddr >> 32;

            set_mem.host2me_addr_lower = tx_buffer.paddr & 0xffffffff;
            set_mem.host2me_addr_upper = tx_buffer.paddr >> 32;

            set_mem.workqueue_size = IPTS_WORKQUEUE_SIZE;
            set_mem.workqueue_item_size = IPTS_WORKQUEUE_ITEM_SIZE;

            ret = sendIPTSCommand(IPTS_CMD_SET_MEM_WINDOW, reinterpret_cast<UInt8 *>(&set_mem), sizeof(set_mem));
            break;
        }
        case IPTS_RSP_SET_MEM_WINDOW:
            ret = sendIPTSCommand(IPTS_CMD_READY_FOR_DATA, nullptr, 0);
            if (ret != kIOReturnSuccess)
                break;
            
            if (!touch_screen_started) {
                if (!touch_screen->start(this)) {
                    touch_screen->detach(this);
                    LOG("Could not start Surface Touch Screen device");
                    ret = kIOReturnError;
                    break;
                }
                touch_screen_started = true;
            }
            
            LOG("IPTS Device is ready");
            state = IPTSDeviceStateStarted;
            sbRetryCount=0;
            setProperty("SB1Ready",kOSBooleanTrue);
            if (!sbEds1 && multitouch) status_interrupt->interruptOccurred(nullptr,this,0);
            
            if (mode == IPTSModeDoorbell) {
                timer->enable();
                timer->setTimeoutMS(IPTS_IDLE_TIMEOUT);
            }
            break;
        case IPTS_RSP_READY_FOR_DATA:
            if (mode == IPTSModeEvent) {
                LOG("Warning, event mode unsupported as it is too lossy and buggy!");
                // Event mode:
                // get current doorbell, manually increase it by 1
                // use doorbell % IPTS_BUFFER_NUM to get corresponding buffer and process it
                // send IPTS_CMD_READY_FOR_DATA for requesting new data
            }
            break;
        case IPTS_RSP_FEEDBACK: {
            if (state != IPTSDeviceStateStopping)
                break;
            
            IPTSFeedbackResponse feedback;
            memcpy(&feedback, rsp->payload, sizeof(feedback));
            if (feedback.buffer < IPTS_BUFFER_NUM - 1) {
                ret = refillBuffer(feedback.buffer + 1);
            } else if (feedback.buffer == IPTS_BUFFER_NUM - 1 && !restart) {
                IPTSFeedbackHeader *header;
                memset(tx_buffer.vaddr, 0, tx_buffer.len);
                
                header = reinterpret_cast<IPTSFeedbackHeader *>(tx_buffer.vaddr);
                header->cmd_type = IPTSFeedbackCommandTypeSoftReset;
                header->buffer = IPTS_TX_BUFFER;
                ret = sendFeedback(IPTS_TX_BUFFER);
            } else
                ret = sendIPTSCommand(IPTS_CMD_CLEAR_MEM_WINDOW, nullptr, 0);
            break;
        }
        case IPTS_RSP_CLEAR_MEM_WINDOW:
            freeDMAResources();
            state = IPTSDeviceStateStopped;
            if (restart) sbScheduleRetry();
            break;
        default:
            LOG("Unhandled response code: 0x%08x", rsp->code);
            break;
    }
    if (ret != kIOReturnSuccess) {
        LOG("Error while handling response 0x%08x", rsp->code);
        stopDevice();
    }
}

bool IntelPreciseTouchStylusDriver::isResponseError(IPTSResponse *rsp) {
    bool error;
    switch (rsp->status) {
    case IPTSCommandSuccess:
    case IPTSCommandCompatCheckFail:
        error = false;
        break;
    case IPTSCommandInvalidParams:
        error = rsp->code != IPTS_RSP_FEEDBACK;
        break;
    case IPTSCommandSensorDisabled:
        error = state != IPTSDeviceStateStopping;
        break;
    default:
        error = true;
        break;
    }
    if (!error)
        return false;

    LOG("Command 0x%08x failed: %d", rsp->code, rsp->status);
    if (rsp->status == IPTSCommandExpectedReset || rsp->status == IPTSCommandUnexpectedReset) {
        LOG("Sensor was reset");
        restartDevice();
    }
    return true;
}

IOReturn IntelPreciseTouchStylusDriver::allocateDMAMemory(IPTSBufferInfo *info, UInt32 size) {
    IOBufferMemoryDescriptor *buf = IOBufferMemoryDescriptor::inTaskWithPhysicalMask(kernel_task, kIODirectionInOut | kIOMemoryPhysicallyContiguous | kIOMemoryKernelUserShared | kIOMapInhibitCache, size, DMA_BIT_MASK(64));
    if (!buf)
        return kIOReturnNoMemory;
    buf->prepare();
    
    IODMACommand *cmd = IODMACommand::withSpecification(kIODMACommandOutputHost64, 64, 0, IODMACommand::kMapped, 0, 4);
    if (!cmd) {
        buf->complete();
        OSSafeReleaseNULL(buf);
        return kIOReturnNoMemory;
    }
    cmd->setMemoryDescriptor(buf);

    IODMACommand::Segment64 seg;
    UInt64 offset = 0;
    UInt32 seg_num = 1;
    if (cmd->gen64IOVMSegments(&offset, &seg, &seg_num) != kIOReturnSuccess) {
        OSSafeReleaseNULL(cmd);
        buf->complete();
        OSSafeReleaseNULL(buf);
        return kIOReturnNoMemory;
    }
    info->paddr = seg.fIOVMAddr;
    info->vaddr = buf->getBytesNoCopy();
    memset(info->vaddr,0,size);
    info->len = size;
    info->buffer = buf;
    info->dma_cmd = cmd;

    return kIOReturnSuccess;
}

IOReturn IntelPreciseTouchStylusDriver::allocateDMAResources(UInt32 dbuff_size, UInt32 fbuff_size)
{
    if (dbuff_size<64 || dbuff_size>65527 || fbuff_size<66 || fbuff_size>65535)
        return kIOReturnBadArgument;
    if (input_buffer && input_buffer->getCapacity()<dbuff_size) return kIOReturnNoMemory;
    for (int i = 0; i < IPTS_BUFFER_NUM; i++) {
        if (allocateDMAMemory(rx_buffer+i, dbuff_size) != kIOReturnSuccess)
            goto release_resources;
    }

    for (int i = 0; i < IPTS_BUFFER_NUM; i++) {
        if (allocateDMAMemory(feedback_buffer+i, fbuff_size) != kIOReturnSuccess)
            goto release_resources;
    }

    if (allocateDMAMemory(&doorbell_buffer, sizeof(UInt32)) != kIOReturnSuccess ||
        allocateDMAMemory(&workqueue_buffer, sizeof(UInt32)) != kIOReturnSuccess ||
        allocateDMAMemory(&tx_buffer, fbuff_size) != kIOReturnSuccess ||
        allocateDMAMemory(&report_desc_buffer, dbuff_size + 8) != kIOReturnSuccess)
        goto release_resources;
    
    // The daemon maps this staging buffer once. A controller reset must
    // only replace the hardware-facing DMA ring, never its userspace view.
    if (input_buffer) return kIOReturnSuccess;
    input_buffer = IOBufferMemoryDescriptor::inTaskWithPhysicalMask(kernel_task, kIODirectionInOut | kIOMemoryPhysicallyContiguous | kIOMemoryKernelUserShared | kIOMapInhibitCache, dbuff_size, DMA_BIT_MASK(64));
    if (!input_buffer)
        goto release_resources;
    input_buffer->prepare();

    return kIOReturnSuccess;
release_resources:
    freeDMAResources();
    return kIOReturnNoMemory;
}

void IntelPreciseTouchStylusDriver::freeDMAMemory(IPTSBufferInfo *info, bool keep_ref) {
    info->dma_cmd->clearMemoryDescriptor();
    OSSafeReleaseNULL(info->dma_cmd);
    info->buffer->complete();
    OSSafeReleaseNULL(info->buffer);
    info->vaddr = nullptr;
    info->paddr = 0;
}

void IntelPreciseTouchStylusDriver::freeDMAResources()
{
    IPTSBufferInfo *buffers = rx_buffer;
    for (int i = 0; i < IPTS_BUFFER_NUM; i++) {
        if (!buffers[i].vaddr)
            continue;
        freeDMAMemory(buffers+i, true);
    }
    buffers = feedback_buffer;
    for (int i = 0; i < IPTS_BUFFER_NUM; i++) {
        if (!buffers[i].vaddr)
            continue;
        freeDMAMemory(buffers+i);
    }

    if (doorbell_buffer.vaddr)
        freeDMAMemory(&doorbell_buffer);
    if (workqueue_buffer.vaddr)
        freeDMAMemory(&workqueue_buffer);
    if (tx_buffer.vaddr)
        freeDMAMemory(&tx_buffer);
    if (report_desc_buffer.vaddr)
        freeDMAMemory(&report_desc_buffer);
    
    if (input_buffer && !(restart && awake)) {
        input_buffer->complete();
        OSSafeReleaseNULL(input_buffer);
    }
}
