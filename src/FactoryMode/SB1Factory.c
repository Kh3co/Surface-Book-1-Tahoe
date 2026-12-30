// Surface Book 1, EC 90.2226.256. Shared by the menu and read-only boot restore.
#include <Uefi.h>
#ifndef SB1_AUTO
static CHAR16 *volatile menuTitle=L"   Factory Mode\r\n";
static EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL *out;
static EFI_SIMPLE_TEXT_INPUT_PROTOCOL *in;
#endif
static EFI_BOOT_SERVICES *bs;
static void micro(unsigned us) { bs->Stall(us); }

#ifdef SB1_HOST_TEST
#include "mock.h"
#else
#include "port.h"
static int supported(void) {
    UINT32 a,b,c,d;
    __asm__ volatile("cpuid":"=a"(a),"=b"(b),"=c"(c),"=d"(d):"a"(1),"c"(0));
    return a==0x406e3 && !(c & (1u<<31));
}
#endif

enum Mode { UNKNOWN=-1, FACTORY=0, CUSTOMER=1 };
enum Notice { READY, VERIFIED, STATE_CHANGED, NOT_APPLIED, UNCERTAIN };
static int readMode(void) {
    U8 version[4], a, b;
    if (!identity(version) || !getByte(0x4e,&a) || a>1) return UNKNOWN;
    micro(1000);
    if (!getByte(0x4e,&b) || a!=b) return UNKNOWN;
    return a;
}
static int probe(void) {
    for (unsigned i=0;i<3;i++) {
        int mode=readMode();
        if (mode!=UNKNOWN) return mode;
        micro(5000);
    }
    return UNKNOWN;
}
static enum Notice apply(int *current,int selected) {
    int before=probe();
    if (before!=*current) {
        *current=before;
        return STATE_CHANGED;
    }
    if (before==UNKNOWN || before==selected || (selected!=FACTORY && selected!=CUSTOMER))
        return READY;
    // Recheck and issue exactly one mode request. Retry reads only.
    int sent=sendByte(0x104,selected==FACTORY ? 4 : 5);
    *current=UNKNOWN;
    for(unsigned i=0;i<4;i++){
        micro(i==0 ? 3000 : 15000);
        *current=readMode();
        if (*current==selected) return sent ? VERIFIED : STATE_CHANGED;
    }
    return *current==UNKNOWN ? UNCERTAIN : NOT_APPLIED;
}

#include "pref.h"

#if defined(SB1_AUTO) || defined(SB1_HOST_TEST)
static void restore(void){
    if(!supported() || loadPref()!=FACTORY)return;
    int m=probe();
    if(m==CUSTOMER)(void)apply(&m,FACTORY);
}
#endif
#ifdef SB1_AUTO
EFI_STATUS EFIAPI efi_main(EFI_HANDLE image, EFI_SYSTEM_TABLE *st){
    (void)image;
    if(st && st->BootServices){
        bs=st->BootServices;
        restore();
    }
    return EFI_SUCCESS;
}
#else
static void text(UINTN attr,CHAR16 *s) {
    out->SetAttribute(out,attr);
    out->OutputString(out,s);
}
static int pref,saveError;
static enum Notice confirm(int *current,int want){
    saveError=0;
    // Disarm first, even if EC access has failed. Only arm after a verified ON.
    if(want==CUSTOMER)saveError=!savePref(CUSTOMER);
    enum Notice r=READY;
    if(*current!=UNKNOWN){
        r=apply(current,want);
        if(*current==want && (r==VERIFIED || r==READY)){
            if(want==FACTORY)saveError=!savePref(FACTORY);
            r=VERIFIED;
        }
    }
    pref=loadPref();
    return r;
}
static void state(int m){
    if(m==FACTORY)text(EFI_YELLOW,L"ON\r\n");
    else if(m==CUSTOMER)text(EFI_LIGHTGREEN,L"OFF\r\n");
    else text(EFI_YELLOW,L"Unavailable\r\n");
}
#include "graphics.h"
#include "touch.h"
#include "returnkey.h"
static int messageFor(int value,enum Notice r){
    if(saveError)return 2;
    if(value==UNKNOWN)return pref==FACTORY?6:7;
    if(r==VERIFIED)return 1;
    if(r==UNCERTAIN)return 3;
    if(r==STATE_CHANGED)return 4;
    if(r==NOT_APPLIED)return 5;
    return 0;
}
static void textMenu(int current,int selected,int message){
    out->SetAttribute(out,EFI_LIGHTGRAY);out->ClearScreen(out);
    text(EFI_WHITE,menuTitle);
    text(EFI_LIGHTGRAY,L"\r\n   Current            ");state(current);
    text(EFI_LIGHTGRAY,L"   Restore on boot    ");state(pref);
    text(EFI_LIGHTGRAY,L"\r\n   ");
    CHAR16 *labels[3]={L"  < Back  ",L"   Off   ",L"   On   "};
    for(int i=0;i<3;i++){
        text(i==selected?EFI_TEXT_ATTR(EFI_BLACK,EFI_CYAN):EFI_LIGHTGRAY,labels[i]);
        text(EFI_LIGHTGRAY,L"   ");
    }
    text(EFI_LIGHTGRAY,L"\r\n\r\n   Left / Right   Select      Enter   Confirm\r\n");
    if(message==1)text(EFI_LIGHTGREEN,L"   Mode and preference verified.\r\n");
    if(message==2)text(EFI_YELLOW,L"   Save unavailable. Check Restore on boot.\r\n");
    if(message==4)text(EFI_YELLOW,L"   State changed. Check mode and select again.\r\n");
    if(message==5)text(EFI_YELLOW,L"   Change failed. Check Current.\r\n");
    if(current==UNKNOWN){
        text(EFI_YELLOW,L"\r\n   EC state unavailable. Press R to retry.\r\n");
        if(pref==FACTORY)text(EFI_LIGHTGRAY,L"   0  Disable automatic restore only\r\n");
    }
}
EFI_STATUS EFIAPI efi_main(EFI_HANDLE image,EFI_SYSTEM_TABLE *st) {
    (void)image;
    if(!st||!st->BootServices||!st->ConIn||!st->ConOut||!st->ConOut->Mode)return EFI_UNSUPPORTED;
    bs=st->BootServices;in=st->ConIn;out=st->ConOut;
    UINTN saved=out->Mode->Attribute;
    BOOLEAN cursor=out->Mode->CursorVisible;
    out->EnableCursor(out,FALSE);
    int match=supported(),current=match?probe():UNKNOWN,selected=0;
    pref=loadPref();saveError=0;
    enum Notice notice=READY;
    EFI_STATUS status=EFI_SUCCESS;
    int graphic=initDisplay(st);
    if(graphic)initTouch(st);
    for(;;){
        int message=messageFor(current,notice);
        if(graphic&&!render(current,selected,message)){graphic=0;mouse=NULL;stopTouch();}
        if(!graphic)textMenu(current,selected,message);
        EFI_INPUT_KEY key={0,0};int activate=0,pointed=0;
        for(;;){
            status=in->ReadKeyStroke(in,&key);
            if(status!=EFI_NOT_READY)break;
            if(touch){
                if(touchTimer){
                    EFI_EVENT events[2]={in->WaitForKey,touchTimer};
                    UINTN idx=0;
                    if(EFI_ERROR(bs->WaitForEvent(2,events,&idx))){
                        bs->CloseEvent(touchTimer);touchTimer=NULL;continue;
                    }
                    if(idx==0)continue;
                }else micro(10000);
                if(pollPointers(&selected,&activate)){status=EFI_SUCCESS;pointed=1;break;}
                continue;
            }
            if(!in->WaitForKey){micro(16000);continue;}
            EFI_EVENT handles[2]={in->WaitForKey,mouse?mouse->WaitForInput:NULL};
            UINTN event=0;
            status=bs->WaitForEvent(mouse?2:1,handles,&event);
            if(EFI_ERROR(status)){if(mouse){mouse=NULL;continue;}break;}
            if(mouse&&event==1&&pointerEvent(&selected,&activate)){pointed=1;break;}
        }
        if(EFI_ERROR(status))break;
        if(!pointed){
            if(touching){
                // A missed finger-up must never lock the keyboard out.
                touchFrom=-1;touching=0;selected=0;mouseGuard=8;
                if(key.UnicodeChar==CHAR_CARRIAGE_RETURN)continue;
            }
            visible=0;pressed=-1;
            if(key.UnicodeChar==CHAR_CARRIAGE_RETURN)activate=1;
            else if(key.UnicodeChar=='r'||key.UnicodeChar=='R'){
                current=match?probe():UNKNOWN;pref=loadPref();selected=0;notice=READY;saveError=0;
            }else if(current==UNKNOWN){
                if(key.UnicodeChar=='0'&&pref==FACTORY)notice=confirm(&current,CUSTOMER);
            }else if(key.ScanCode==SCAN_LEFT)selected=(selected+2)%3;
            else if(key.ScanCode==SCAN_RIGHT)selected=(selected+1)%3;
            else if(key.UnicodeChar=='0')selected=1;
            else if(key.UnicodeChar=='1')selected=2;
        }
        if(!activate){if(selected!=0 && notice==VERIFIED)notice=READY;continue;}
        if(!selected){
            if(!pointed)settleBackKey();
            break;
        }
        if(current!=UNKNOWN)notice=confirm(&current,selected==2?FACTORY:CUSTOMER);
        selected=0;
    }
    stopTouch();
    if(pixels){bs->FreePool(pixels);pixels=NULL;}
    out->SetAttribute(out,saved);out->ClearScreen(out);out->EnableCursor(out,cursor);
    return status;
}
#endif


