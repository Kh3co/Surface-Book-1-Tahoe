// Placeholder only. tools/prepare.py binds the target ESP on a local copy.
#include <Protocol/SimpleFileSystem.h>
#include <Protocol/DevicePath.h>
static EFI_GUID fsGuid=EFI_SIMPLE_FILE_SYSTEM_PROTOCOL_GUID;
static EFI_GUID dpGuid=EFI_DEVICE_PATH_PROTOCOL_GUID;
static EFI_GUID *volatile fsId=&fsGuid; // keep PE relocations even in the tiny driver
static volatile EFI_GUID esp={0x12345678,0x1234,0x4abc,{0x90,0xab,0xcd,0xef,0x12,0x34,0x56,0x78}};
static int equal(const U8 *x,const volatile U8 *y,UINTN n){
    for(UINTN i=0;i<n;i++) if(x[i]!=y[i]) return 0;
    return 1;
}
static int isTarget(EFI_DEVICE_PATH_PROTOCOL *p){
    for(int i=0;p && i<64 && p->Type!=END_DEVICE_PATH_TYPE;i++){
        UINTN n=p->Length[0]+256u*p->Length[1];
        if(n<sizeof(*p)||n>4096)return 0;
        if(p->Type==MEDIA_DEVICE_PATH && p->SubType==MEDIA_HARDDRIVE_DP){
            HARDDRIVE_DEVICE_PATH *hd=(HARDDRIVE_DEVICE_PATH*)p;
            return n==sizeof(*hd) && hd->SignatureType==SIGNATURE_TYPE_GUID &&
                equal(hd->Signature,(const volatile U8*)&esp,16);
        }
        p=(EFI_DEVICE_PATH_PROTOCOL*)((U8*)p+n);
    }
    return 0;
}
static EFI_FILE_PROTOCOL *preferenceFile(int writable){
    EFI_HANDLE *list=NULL, found=NULL;
    UINTN count=0;
    if(EFI_ERROR(bs->LocateHandleBuffer(ByProtocol,fsId,NULL,&count,&list))) return NULL;
    for(UINTN i=0;i<count;i++){
        EFI_DEVICE_PATH_PROTOCOL *path=NULL;
        if(EFI_ERROR(bs->HandleProtocol(list[i],&dpGuid,(VOID**)&path))||!isTarget(path))continue;
        if(found){found=NULL;break;}
        found=list[i];
    }
    bs->FreePool(list);
    EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *fs=NULL;
    EFI_FILE_PROTOCOL *root=NULL,*f=NULL;
    if(!found || EFI_ERROR(bs->HandleProtocol(found,fsId,(VOID**)&fs)) ||
       EFI_ERROR(fs->OpenVolume(fs,&root)))return NULL;
    EFI_STATUS e=root->Open(root,&f,L"\\EFI\\OC\\FactoryMode.txt",
        EFI_FILE_MODE_READ|(writable?EFI_FILE_MODE_WRITE:0),0);
    root->Close(root);
    return EFI_ERROR(e)?NULL:f;
}
static const char offValue[]="SB1_FACTORY_V1=OFF\r\n", onValue[]="SB1_FACTORY_V1=ON \r\n";
static int readFile(EFI_FILE_PROTOCOL *f){
    U8 buf[sizeof(offValue)];
    UINTN n=sizeof(buf);
    if(EFI_ERROR(f->Read(f,&n,buf)) || n!=sizeof(buf)-1)return UNKNOWN;
    if(equal(buf,(const U8*)onValue,n))return FACTORY;
    if(equal(buf,(const U8*)offValue,n))return CUSTOMER;
    return UNKNOWN;
}
static int loadPref(void){
    EFI_FILE_PROTOCOL *f=preferenceFile(0);
    if(!f)return UNKNOWN;
    int v=readFile(f);
    f->Close(f);
    return v;
}
#ifndef SB1_AUTO
static int savePref(int want){
    if(want!=FACTORY && want!=CUSTOMER)return 0;
    int old=loadPref();
    if(old==want)return 1;
    if(old==UNKNOWN)return 0;
    EFI_FILE_PROTOCOL *f=preferenceFile(1);
    if(!f)return 0;
    UINTN n=3;
    int ok=readFile(f)==old && !EFI_ERROR(f->SetPosition(f,15)) &&
        !EFI_ERROR(f->Write(f,&n,(VOID*)((want==FACTORY?onValue:offValue)+15))) &&
        n==3 && !EFI_ERROR(f->Flush(f));
    EFI_STATUS e=f->Close(f);
    return ok && !EFI_ERROR(e) && loadPref()==want;
}
#endif


