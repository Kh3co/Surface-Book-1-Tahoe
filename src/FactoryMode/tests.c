#define SB1_HOST_TEST
#include "SB1Factory.c"
static int success,failed,unknown;
static const char* keys;
static EFI_STATUS EFIAPI readKey(EFI_SIMPLE_TEXT_INPUT_PROTOCOL *i,EFI_INPUT_KEY*k) {
    char c=*keys;
    if(!c) return EFI_DEVICE_ERROR;
    keys++;
    if(c=='B') k->UnicodeChar=13;
    else if(c=='L') k->ScanCode=SCAN_LEFT;
    else if(c=='R') k->ScanCode=SCAN_RIGHT;
    else k->UnicodeChar=c=='E'?13:c;
    return EFI_SUCCESS;
}
static EFI_STATUS EFIAPI stall(UINTN n){return 0;}
static EFI_STATUS EFIAPI clear(EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL *s){return 0;}
static EFI_STATUS EFIAPI attr(EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL *s,UINTN a){s->Mode->Attribute=(INT32)a;return 0;}
static EFI_STATUS EFIAPI cursor(EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL *s,BOOLEAN b){s->Mode->CursorVisible=b;return 0;}
static int eq(CHAR16*s,CHAR16*p){while(*p&&*p==*s)p++,s++;return !*p;}
static EFI_STATUS EFIAPI print(EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL *s,CHAR16*t){
    if(eq(t,L"   Mode and preference verified."))success++;
    if(eq(t,L"   Change failed."))failed++;
    if(eq(t,L"\r\n   EC state unavailable."))unknown++;
    return 0;
}
static EFI_SIMPLE_TEXT_OUTPUT_MODE mode={.Attribute=7,.CursorVisible=TRUE};
static EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL con={.Mode=&mode,.OutputString=print,.EnableCursor=cursor,.ClearScreen=clear,.SetAttribute=attr};
static EFI_SIMPLE_TEXT_INPUT_PROTOCOL keyboard={.ReadKeyStroke=readKey};
static EFI_BOOT_SERVICES boot={.Stall=stall};
static EFI_SYSTEM_TABLE systemTable={.ConIn=&keyboard,.ConOut=&con,.BootServices=&boot};
static int run(char *input,int at,int end,int commands,int ok) {
    keys=input;actual=at;success=failed=unknown=writes=versionCalls=0;
    EFI_STATUS st=efi_main(0,&systemTable);
    return !EFI_ERROR(st)&&actual==end&&writes==commands&&success==ok&&mode.CursorVisible&&mode.Attribute==7;
}
#define CHECK(x) if(!(x))return __LINE__
#include "diskmock.h"
#include "displaytest.inc"
#include "touchtest.inc"
#include "returntest.inc"
int mainCRTStartup(void){
    init();
    CHECK(loadPref()==CUSTOMER);
    CHECK(run("RLB",1,1,0,0) && changes==0);
    versionCalls=0;restore();CHECK(!writes&&!versionCalls);
    CHECK(run("1EB",1,0,1,1) && loadPref()==FACTORY && changes==1);
    CHECK(run("1EB",0,0,0,1) && changes==1);
    restore();CHECK(writes==0);
    for(int i=0;i<5;i++){actual=CUSTOMER;writes=0;restore();CHECK(writes==1&&actual==FACTORY&&changes==1);}
    CHECK(run("0EB",0,1,1,1) && loadPref()==CUSTOMER && changes==2);
    restore();CHECK(writes==1&&actual==CUSTOMER);
    CHECK(run("1EB",0,0,0,1)&&loadPref()==FACTORY);
    CHECK(run("0EB",1,1,0,1)&&loadPref()==CUSTOMER);
    CHECK(run("RREB",1,0,1,1));
    CHECK(run("0E1EB",0,0,2,2));
    denied=1;CHECK(run("0EB",0,1,1,0)&&saveError&&loadPref()==FACTORY);
    denied=0;CHECK(run("0EB",1,1,0,1));
    denied=1;CHECK(run("1EB",1,0,1,0)&&saveError&&loadPref()==CUSTOMER);
    denied=0;fail=1;CHECK(run("1EB",1,1,1,0)&&failed&&loadPref()==CUSTOMER);
    fail=2;CHECK(run("1EB",1,1,1,0)&&failed&&loadPref()==CUSTOMER);
    fail=3;CHECK(run("1EB",1,0,1,0)&&unknown&&loadPref()==CUSTOMER);
    fail=0;valid=1;flaky=1;CHECK(run("1EB",1,1,0,0)&&unknown);
    flaky=0;external=1;CHECK(run("1EB",1,0,0,0)&&loadPref()==CUSTOMER);
    external=0;flushError=1;CHECK(!savePref(FACTORY));
    flushError=0;CHECK(savePref(FACTORY));
    actual=CUSTOMER;writes=versionCalls=0;
    drives=0;restore();CHECK(!versionCalls);
    drives=2;restore();CHECK(!versionCalls);
    drives=1;hd.Signature[0]^=1;restore();CHECK(!versionCalls);hd.Signature[0]^=1;
    bytes=19;restore();CHECK(!versionCalls);
    bytes=21;restore();CHECK(!versionCalls);
    bytes=20;disk[16]='?';restore();CHECK(!versionCalls);disk[16]='N';
    hw=0;restore();CHECK(!versionCalls);hw=1;
    valid=0;restore();CHECK(versionCalls==3&&!writes);
    CHECK(run("0B",1,1,0,0)&&loadPref()==CUSTOMER);
    valid=1;CHECK(savePref(FACTORY));fail=2;restore();CHECK(writes==1&&actual==CUSTOMER);
    CHECK(run("0EB",0,0,1,0)&&failed&&loadPref()==CUSTOMER);
    int disp=displayTests();
    if(disp)return disp;
    int taps=touchTests();
    if(taps)return taps;
    return returnTests();
}
