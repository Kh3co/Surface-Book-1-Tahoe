static HARDDRIVE_DEVICE_PATH hd;
static EFI_HANDLE handles[2]={(VOID*)1,(VOID*)2};
static UINTN drives=1,pos,bytes=20;
static int denied,flushError,changes;
static U8 disk[32]="SB1_FACTORY_V1=OFF\r\n";
static EFI_STATUS EFIAPI find(EFI_LOCATE_SEARCH_TYPE t,EFI_GUID*g,void*k,UINTN*n,EFI_HANDLE**l){
    *n=drives;*l=handles;return EFI_SUCCESS;
}
static EFI_STATUS EFIAPI release(VOID *p){return 0;}
static EFI_STATUS EFIAPI readF(EFI_FILE_PROTOCOL*f,UINTN*n,void*b){
    if(*n>bytes-pos)*n=bytes-pos;
    for(UINTN i=0;i<*n;i++)((U8*)b)[i]=disk[pos++];
    return 0;
}
static EFI_STATUS EFIAPI writeF(EFI_FILE_PROTOCOL*f,UINTN*n,void*b){
    if(*n!=3||pos!=15)return EFI_DEVICE_ERROR;
    changes++;
    for(UINTN i=0;i<*n;i++)disk[pos++]=((U8*)b)[i];
    return 0;
}
static EFI_STATUS EFIAPI seek(EFI_FILE_PROTOCOL*f,UINT64 p){pos=p;return 0;}
static EFI_STATUS EFIAPI flush(EFI_FILE_PROTOCOL*f){return flushError?EFI_DEVICE_ERROR:0;}
static EFI_STATUS EFIAPI closeF(EFI_FILE_PROTOCOL*f){return 0;}
static EFI_FILE_PROTOCOL file={.Read=readF,.Write=writeF,.Flush=flush,.Close=closeF,.SetPosition=seek};
static EFI_STATUS EFIAPI openF(EFI_FILE_PROTOCOL*f,EFI_FILE_PROTOCOL**p,CHAR16*n,UINT64 m,UINT64 a){
    if(m!=1 && (denied||m!=3))return EFI_WRITE_PROTECTED;
    pos=0;*p=&file;return 0;
}
static EFI_FILE_PROTOCOL root={.Close=closeF,.Open=openF};
static EFI_STATUS EFIAPI openV(EFI_SIMPLE_FILE_SYSTEM_PROTOCOL*f,EFI_FILE_PROTOCOL**p){*p=&root;return 0;}
static EFI_SIMPLE_FILE_SYSTEM_PROTOCOL fs={.OpenVolume=openV};
static EFI_STATUS EFIAPI handle(EFI_HANDLE h,EFI_GUID*g,VOID**p){
    if(g==&dpGuid)*p=&hd;
    else if(g==fsId)*p=&fs;
    else return EFI_NOT_FOUND;
    return 0;
}
static void init(void){
    hd.Header.Type=MEDIA_DEVICE_PATH;hd.Header.SubType=MEDIA_HARDDRIVE_DP;
    hd.Header.Length[0]=sizeof(hd);
    hd.SignatureType=SIGNATURE_TYPE_GUID;
    for(int i=0;i<16;i++)hd.Signature[i]=((U8*)&esp)[i];
    boot.LocateHandleBuffer=find;boot.HandleProtocol=handle;boot.FreePool=release;
    bs=&boot;
}