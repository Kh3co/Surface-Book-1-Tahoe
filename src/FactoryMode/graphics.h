#include <Protocol/GraphicsOutput.h>
#include <Protocol/SimplePointer.h>
typedef EFI_GRAPHICS_OUTPUT_BLT_PIXEL Pixel;
typedef struct {unsigned w,h;const U8 *runs;} Sprite;
#include "sprites.h"
static EFI_GUID gopId=EFI_GRAPHICS_OUTPUT_PROTOCOL_GUID;
static EFI_GUID mouseId=EFI_SIMPLE_POINTER_PROTOCOL_GUID;
static EFI_GRAPHICS_OUTPUT_PROTOCOL *gop;
static EFI_SIMPLE_POINTER_PROTOCOL *mouse;
static Pixel *pixels;
static UINTN sw,sh,x0,y0,bw,bh,scale;
static int px,py,visible,down,pressed;
static int initDisplay(EFI_SYSTEM_TABLE *st){
    gop=NULL;mouse=NULL;pixels=NULL;
    if(!bs->AllocatePool || !bs->FreePool)return 0;
    if(!st->ConsoleOutHandle || !bs->HandleProtocol ||
       EFI_ERROR(bs->HandleProtocol(st->ConsoleOutHandle,&gopId,(VOID**)&gop)) || !gop){
        gop=NULL;
        if(!bs->LocateProtocol || EFI_ERROR(bs->LocateProtocol(&gopId,NULL,(VOID**)&gop)))return 0;
    }
    if(!gop || !gop->Blt || !gop->Mode || !gop->Mode->Info)return 0;
    sw=gop->Mode->Info->HorizontalResolution;sh=gop->Mode->Info->VerticalResolution;
    if(sw<660||sh<420||sw>16384||sh>16384)return 0;
    scale=(sw>=2304 && sh>=1152)?2:1;
    bw=660*scale;bh=420*scale;x0=(sw-bw)/2;y0=(sh-bh)/2;
    if(EFI_ERROR(bs->AllocatePool(EfiLoaderData,bw*bh*sizeof(Pixel),(VOID**)&pixels)))return 0;
    if(!bs->LocateProtocol || EFI_ERROR(bs->LocateProtocol(&mouseId,NULL,(VOID**)&mouse)) ||
        !mouse || !mouse->Mode || !mouse->GetState || !mouse->WaitForInput)mouse=NULL;
    px=(int)(sw/2);py=(int)(sh/2);visible=down=0;pressed=-1;
    Pixel black={0,0,0,0};
    if(EFI_ERROR(gop->Blt(gop,&black,EfiBltVideoFill,0,0,0,0,sw,sh,0))){
        bs->FreePool(pixels);pixels=NULL;mouse=NULL;return 0;
    }
    return 1;
}
static void stamp(const Sprite *s,int x,int y,int masked){
    const U8 *b=s->runs;UINTN left=0;Pixel col={0,0,0,0};
    for(unsigned j=0;j<s->h;j++){
        int dy=y+(int)(j*scale/2);
        for(unsigned i=0;i<s->w;i++){
            if(!left){left=b[0];col.Blue=b[1];col.Green=b[2];col.Red=b[3];b+=4;}
            left--;
            if(scale==1&&((j|i)&1))continue;
            int dx=x+(int)(i*scale/2);
            if(dx<0||dy<0||(UINTN)dx>=bw||(UINTN)dy>=bh)continue;
            if(!masked||col.Blue||col.Green||col.Red)pixels[dy*bw+dx]=col;
        }
    }
}
static int render(int current,int sel,int message){
    Pixel black={0,0,0,0};
    for(UINTN i=0;i<bw*bh;i++)pixels[i]=black;
    stamp(&title,180*scale,28*scale,0);
    stamp(lines[(current<0?2:current)+3*(pref<0?2:pref)],65*scale,78*scale,0);
    for(int i=0;i<3;i++)stamp(items[i],(60+i*190)*scale,130*scale,0);
    stamp(&arrow,(120+sel*190)*scale,297*scale,0);
    if(message)stamp(msgs[message],50*scale,360*scale,0);
    if(visible)stamp(&pointer,px-(int)x0,py-(int)y0,1);
    return !EFI_ERROR(gop->Blt(gop,pixels,EfiBltBufferToVideo,0,0,x0,y0,bw,bh,bw*sizeof(Pixel)));
}
static int shiftPointer(INT32 delta,UINT64 res){
    INT64 move=delta;
    if(res && res<=1000000)move=move*6/(INT64)res;
    if(!move && delta)move=delta<0?-1:1;
    return (int)(move>90?90:(move< -90?-90:move))*(int)scale;
}
static int itemAt(int sx,int sy){
    int x=(sx-(int)x0)/(int)scale,y=(sy-(int)y0)/(int)scale;
    if(y<130||y>337)return -1;
    for(int i=0;i<3;i++)if(x>=60+i*190 && x<220+i*190)return i;
    return -1;
}
static int pointerEvent(int *sel,int *activate){
    EFI_SIMPLE_POINTER_STATE v;
    EFI_STATUS st=mouse->GetState(mouse,&v);
    if(st==EFI_NOT_READY)return 0;
    if(EFI_ERROR(st)){mouse=NULL;visible=0;return 1;}
    if(!v.RelativeMovementX&&!v.RelativeMovementY&&down==!!v.LeftButton)return 0;
    int wasVisible=visible;
    visible=1;
    px+=shiftPointer(v.RelativeMovementX,mouse->Mode->ResolutionX);
    py+=shiftPointer(v.RelativeMovementY,mouse->Mode->ResolutionY);
    if(px<(int)x0)px=(int)x0;if(px>=(int)(x0+bw))px=(int)(x0+bw)-1;
    if(py<(int)y0)py=(int)y0;if(py>=(int)(y0+bh))py=(int)(y0+bh)-1;
    int hit=itemAt(px,py);
    if(hit>=0)*sel=hit;
    if(v.LeftButton&&!down)pressed=wasVisible?hit:-1;
    if(!v.LeftButton&&down){if(hit>=0&&hit==pressed)*activate=1;pressed=-1;}
    down=!!v.LeftButton;
    return 1;
}
