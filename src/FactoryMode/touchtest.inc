static EFI_ABSOLUTE_POINTER_MODE tm={
    .AbsoluteMinX=125,.AbsoluteMaxX=30125,.AbsoluteMinY=250,.AbsoluteMaxY=20250
};
static const char *finger;
static EFI_STATUS EFIAPI getTouch(EFI_ABSOLUTE_POINTER_PROTOCOL *dev,EFI_ABSOLUTE_POINTER_STATE *s){
    char c=*finger;
    if(!c)return EFI_NOT_READY;
    finger++;
    if(c=='.')return EFI_NOT_READY;
    if(c=='!')return EFI_DEVICE_ERROR;
    s->ActiveButtons=(c>='A' && c<='Z')?EFI_ABSP_TouchActive:0;
    c|=32;
    int x=c=='b'?-190:c=='f'?0:c=='n'?190:320;
    s->CurrentX=125+(sw/2+(INT64)x*scale)*30000/sw;
    s->CurrentY=250+sh/2*20000/sh;
    s->CurrentZ=0;
    return EFI_SUCCESS;
}
static EFI_ABSOLUTE_POINTER_PROTOCOL devTouch={.GetState=getTouch,.Mode=&tm};
static EFI_STATUS EFIAPI locateTouch(EFI_GUID *id,VOID *reg,VOID **outp){
    if(id==&touchId){*outp=&devTouch;return 0;}
    return locateScreen(id,reg,outp);
}
static EFI_STATUS EFIAPI noKeyboard(EFI_SIMPLE_TEXT_INPUT_PROTOCOL *i,EFI_INPUT_KEY *key){
    return *finger ? EFI_NOT_READY : EFI_DEVICE_ERROR;
}
static unsigned opened,closed,waited;
static EFI_STATUS EFIAPI fakeCreate(UINT32 type,EFI_TPL tpl,EFI_EVENT_NOTIFY notify,VOID *ctx,EFI_EVENT *event){
    if(type!=EVT_TIMER)return EFI_UNSUPPORTED;
    *event=&opened;opened++;return 0;
}
static EFI_STATUS EFIAPI fakeTimer(EFI_EVENT ev,EFI_TIMER_DELAY delay,UINT64 ticks){
    return ev==&opened && delay==TimerPeriodic && ticks==100000?0:EFI_INVALID_PARAMETER;
}
static EFI_STATUS EFIAPI fakeClose(EFI_EVENT ev){closed++;return 0;}
static EFI_STATUS EFIAPI fakeEvents(UINTN n,EFI_EVENT *events,UINTN *idx){
    if(n!=2 || events[1]!=&opened)return EFI_DEVICE_ERROR;
    waited++;*idx=1;return 0;
}
static int touchTests(void){
    boot.LocateProtocol=locateTouch;
    keyboard.ReadKeyStroke=noKeyboard;
    info.HorizontalResolution=3000;info.VerticalResolution=2000;
    // Release on Back. Touch already in flight when opening is ignored.
    changes=0;
    finger="NNn.Bb";CHECK(run("",1,1,0,0)&&!*finger&&!changes);
    boot.CreateEvent=fakeCreate;boot.SetTimer=fakeTimer;boot.CloseEvent=fakeClose;
    keyboard.WaitForKey=&keyboard;boot.WaitForEvent=fakeEvents;
    finger=".BBb";CHECK(run("",1,1,0,0)&&!*finger&&!changes);
    CHECK(opened==1&&closed==1&&waited==3);
    finger=".N.NnFfBb";CHECK(run("",1,1,2,0)&&!*finger&&changes==2);
    finger=".NXNnNfXnXxBb";CHECK(run("",1,1,0,0)&&!*finger&&changes==2);
    info.HorizontalResolution=1024;info.VerticalResolution=768;
    finger=".NnBb";CHECK(run("",1,0,1,0)&&!*finger&&changes==3);
    finger=".FfBb";CHECK(run("",0,1,1,0)&&!*finger&&changes==4);
    finger=".N!";CHECK(!run("",1,1,0,0)&&!writes&&!touch&&!touchTimer&&pixels==NULL);
    CHECK(closed==opened);
    keyboard.WaitForKey=NULL;
    tm.AbsoluteMaxX=tm.AbsoluteMinX;
    keyboard.ReadKeyStroke=readKey;
    CHECK(run("E",1,1,0,0)&&!touch&&!touchTimer);
    boot.LocateProtocol=locateScreen;
    return 0;
}
