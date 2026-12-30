#include <Protocol/AbsolutePointer.h>
static EFI_GUID touchId=EFI_ABSOLUTE_POINTER_PROTOCOL_GUID;
static EFI_ABSOLUTE_POINTER_PROTOCOL *touch;
static EFI_EVENT touchTimer;
static int touching,touchFrom,mouseGuard;

// Match OpenCanopy's console-first absolute pointer selection. Some
// firmwares do not signal WaitForInput for the final finger-up report.
static int usableTouch(EFI_ABSOLUTE_POINTER_PROTOCOL *dev){
    if(!dev || !dev->GetState || !dev->Mode)return 0;
    EFI_ABSOLUTE_POINTER_MODE *m=dev->Mode;
    return m->AbsoluteMaxX>m->AbsoluteMinX && m->AbsoluteMaxY>m->AbsoluteMinY &&
        m->AbsoluteMaxX-m->AbsoluteMinX<=0xffffffffULL &&
        m->AbsoluteMaxY-m->AbsoluteMinY<=0xffffffffULL;
}
static void stopTouch(void){
    if(touchTimer){bs->CloseEvent(touchTimer);touchTimer=NULL;}
    touch=NULL;touchFrom=-1;touching=mouseGuard=0;
}
static void initTouch(EFI_SYSTEM_TABLE *st){
    stopTouch();
    EFI_ABSOLUTE_POINTER_PROTOCOL *dev=NULL;
    if(!st->ConsoleInHandle || !bs->HandleProtocol ||
       EFI_ERROR(bs->HandleProtocol(st->ConsoleInHandle,&touchId,(VOID**)&dev)) ||
       !usableTouch(dev)){
        dev=NULL;
        if(!bs->LocateProtocol || EFI_ERROR(bs->LocateProtocol(&touchId,NULL,(VOID**)&dev)) ||
           !usableTouch(dev))return;
    }
    touch=dev;
    EFI_ABSOLUTE_POINTER_STATE state;
    if(!EFI_ERROR(dev->GetState(dev,&state)) && (state.ActiveButtons&EFI_ABSP_TouchActive)){
        // A finger already down during entry belongs to the parent.
        touching=1;mouseGuard=8;
    }
    EFI_EVENT timer=NULL;
    if(bs->CreateEvent && bs->SetTimer && bs->CloseEvent && in->WaitForKey &&
       !EFI_ERROR(bs->CreateEvent(EVT_TIMER,TPL_APPLICATION,NULL,NULL,&timer))){
        if(!EFI_ERROR(bs->SetTimer(timer,TimerPeriodic,100000)))touchTimer=timer;
        else bs->CloseEvent(timer);
    }
}
static int touchEvent(int *sel,int *activate){
    EFI_ABSOLUTE_POINTER_STATE s;
    EFI_STATUS err=touch->GetState(touch,&s);
    if(err==EFI_NOT_READY)return 0;
    if(EFI_ERROR(err)||!usableTouch(touch)){
        int cancel=touching;
        stopTouch();
        if(cancel)*sel=0;
        return cancel;
    }
    int active=!!(s.ActiveButtons&EFI_ABSP_TouchActive);
    if(!active&&!touching)return 0;
    EFI_ABSOLUTE_POINTER_MODE *m=touch->Mode;
    int hit=-1;
    if(s.CurrentX>=m->AbsoluteMinX && s.CurrentX<=m->AbsoluteMaxX &&
       s.CurrentY>=m->AbsoluteMinY && s.CurrentY<=m->AbsoluteMaxY){
        int x=(int)((s.CurrentX-m->AbsoluteMinX)*sw/(m->AbsoluteMaxX-m->AbsoluteMinX));
        int y=(int)((s.CurrentY-m->AbsoluteMinY)*sh/(m->AbsoluteMaxY-m->AbsoluteMinY));
        hit=itemAt(x,y);
    }
    // Ignore a second, emulated mouse click from the same contact.
    visible=down=0;pressed=-1;mouseGuard=8;
    if(active){
        if(!touching){
            touching=1;touchFrom=hit;
            if(hit>=0)*sel=hit;
            return 1;
        }
        if(touchFrom>=0 && hit!=touchFrom){
            touchFrom=-1;*sel=0;return 1;
        }
        return 0;
    }
    touching=0;
    if(touchFrom>=0){
        if(hit==touchFrom){*sel=hit;*activate=1;}
        else *sel=0;
    }
    touchFrom=-1;
    return 1;
}
static int pollPointers(int *sel,int *activate){
    int updated=touchEvent(sel,activate);
    if(touching||mouseGuard){
        if(mouseGuard)mouseGuard--;
        if(mouse){
            EFI_SIMPLE_POINTER_STATE skip;
            mouse->GetState(mouse,&skip);
        }
    }else if(!updated && mouse)updated=pointerEvent(sel,activate);
    return updated;
}
