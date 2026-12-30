static Pixel canvas[1320*840];
static int blits,bad,failblt;
static EFI_STATUS EFIAPI alloc(EFI_MEMORY_TYPE t,UINTN n,void **dst){
    if(n>sizeof(canvas))return EFI_OUT_OF_RESOURCES;
    *dst=canvas;return EFI_SUCCESS;
}
static EFI_STATUS EFIAPI blit(EFI_GRAPHICS_OUTPUT_PROTOCOL*p,Pixel*b,EFI_GRAPHICS_OUTPUT_BLT_OPERATION op,UINTN l,UINTN t,UINTN x,UINTN y,UINTN w,UINTN h,UINTN stride){
    if(op==EfiBltVideoFill)return EFI_SUCCESS;
    if(failblt)return EFI_DEVICE_ERROR;
    if(x+w>sw||y+h>sh||w!=bw||h!=bh||stride!=bw*4)bad=1;
    int lit=0;
    for(UINTN i=0;i<w*h;i++)if(b[i].Green>128)lit++;
    if(lit<500)bad=1;
    blits++;return 0;
}
static EFI_GRAPHICS_OUTPUT_MODE_INFORMATION info;
static EFI_GRAPHICS_OUTPUT_PROTOCOL_MODE modeG={.Info=&info};
static EFI_GRAPHICS_OUTPUT_PROTOCOL proto={.Blt=blit,.Mode=&modeG};
static EFI_STATUS EFIAPI locateScreen(EFI_GUID*g,VOID*registration,VOID**p){
    if(g!=&gopId)return EFI_NOT_FOUND;
    *p=&proto;return EFI_SUCCESS;
}
static EFI_STATUS EFIAPI graphicHandle(EFI_HANDLE h,EFI_GUID*g,VOID**p){
    if(g==&gopId){*p=&proto;return 0;}return handle(h,g,p);
}
static EFI_SIMPLE_POINTER_STATE point;
static EFI_STATUS EFIAPI sampleMouse(EFI_SIMPLE_POINTER_PROTOCOL *s,EFI_SIMPLE_POINTER_STATE *v){
    *v=point;return 0;
}
static EFI_SIMPLE_POINTER_MODE ptrMode={.ResolutionX=6,.ResolutionY=6};
static EFI_SIMPLE_POINTER_PROTOCOL ptr={.GetState=sampleMouse,.Mode=&ptrMode};
static int displayTests(void){
    fail=0;valid=1;changes=0;
    CHECK(run("E",0,0,0,0)&&changes==0);
    CHECK(run("RLE",1,1,0,0)&&changes==0);
    CHECK(run("LRE",0,0,0,0)&&changes==0);
    CHECK(run("RREE",1,0,1,1)&&loadPref()==FACTORY);
    CHECK(run("REE",0,1,1,1)&&loadPref()==CUSTOMER);
    systemTable.ConsoleOutHandle=(VOID*)4;boot.HandleProtocol=graphicHandle;boot.AllocatePool=alloc;
    info.HorizontalResolution=3000;info.VerticalResolution=2000;
    CHECK(run("RREE",1,0,1,0)&&blits==4&&!bad&&scale==2&&pixels==NULL);
    info.HorizontalResolution=1024;info.VerticalResolution=768;
    CHECK(run("REE",0,1,1,0)&&blits==7&&!bad&&scale==1);
    systemTable.ConsoleOutHandle=NULL;boot.LocateProtocol=locateScreen;
    CHECK(run("E",0,0,0,0)&&blits==8&&!bad&&pixels==NULL);
    failblt=1;
    CHECK(run("RREE",1,0,1,1)&&pixels==NULL);
    failblt=0;info.HorizontalResolution=640;info.VerticalResolution=480;
    CHECK(run("REE",0,1,1,1)&&!bad&&pixels==NULL);
    mouse=&ptr;int sel=0,a=0;visible=down=0;pressed=-1;
    scale=2;bw=1320;bh=840;x0=840;y0=580;
    px=x0+280;py=y0+400;
    point.LeftButton=1;pointerEvent(&sel,&a);point.LeftButton=0;pointerEvent(&sel,&a);
    CHECK(!a);
    point.LeftButton=1;pointerEvent(&sel,&a);point.LeftButton=0;pointerEvent(&sel,&a);
    CHECK(a&&sel==0);
    a=0;point.LeftButton=1;pointerEvent(&sel,&a);px=x0+1040;point.LeftButton=0;pointerEvent(&sel,&a);
    CHECK(!a);
    point.LeftButton=1;pointerEvent(&sel,&a);point.LeftButton=0;pointerEvent(&sel,&a);
    CHECK(a&&sel==2);
    return 0;
}
