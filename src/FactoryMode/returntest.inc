// Scripted input times are relative to the first Back activation.
static unsigned elapsedMs,heldMs,received;
static const unsigned *schedule;
static int started,mapBroken;
static APPLE_KEY_CODE heldCode;
static EFI_STATUS EFIAPI fakeWait(UINTN us){
    if(started)elapsedMs+=(unsigned)(us/1000);
    return EFI_SUCCESS;
}
static EFI_STATUS EFIAPI scriptedKey(EFI_SIMPLE_TEXT_INPUT_PROTOCOL *dev,EFI_INPUT_KEY *k){
    if(schedule[received]>elapsedMs)return EFI_NOT_READY;
    k->UnicodeChar=CHAR_CARRIAGE_RETURN;
    started=1;received++;
    return EFI_SUCCESS;
}
static EFI_STATUS EFIAPI getHeld(APPLE_KEY_MAP_AGGREGATOR_PROTOCOL *p,
    APPLE_MODIFIER_MAP *mods,UINTN *len,APPLE_KEY_CODE *keysOut){
    if(mapBroken)return EFI_DEVICE_ERROR;
    *mods=0;*len=elapsedMs<heldMs?1:0;
    if(*len)keysOut[0]=heldCode;
    return EFI_SUCCESS;
}
static APPLE_KEY_MAP_AGGREGATOR_PROTOCOL testMap={
    .Revision=APPLE_KEY_MAP_AGGREGATOR_PROTOCOL_REVISION,.GetKeyStrokes=getHeld
};
static EFI_STATUS EFIAPI locateKeys(EFI_GUID *id,VOID *p,VOID **result){
    if(id!=&keyMapId || !heldCode)return EFI_NOT_FOUND;
    *result=&testMap;return EFI_SUCCESS;
}
static int scriptedBack(const unsigned *times,APPLE_KEY_CODE code,unsigned duration){
    schedule=times;heldMs=duration;heldCode=code;
    started=elapsedMs=received=0;
    int savedChanges=changes;
    return run("",1,1,0,0) && changes==savedChanges;
}
static int returnTests(void){
    const unsigned tap[]={0,800,99999};
    const unsigned repeats[]={0,5,50,265,500,545,590,635,680,1000,99999};
    keyboard.ReadKeyStroke=scriptedKey;
    boot.LocateProtocol=locateKeys;boot.Stall=fakeWait;
    CHECK(scriptedBack(tap,AppleHidUsbKbUsageKeyEnter,85));
    CHECK(received==1 && elapsedMs==520);
    // The next deliberate key belongs to OpenCore.
    EFI_INPUT_KEY next={0,0};
    elapsedMs=800;
    CHECK(scriptedKey(&keyboard,&next)==EFI_SUCCESS && next.UnicodeChar==13);
    CHECK(scriptedBack(repeats,0,0));
    CHECK(received==9 && elapsedMs==830);
    CHECK(scriptedBack(repeats,AppleHidUsbKbUsageKeyPadEnter,750));
    CHECK(received==9 && elapsedMs>=895 && elapsedMs<1000);
    CHECK(scriptedBack(tap,AppleHidUsbKbUsageKeyReturn,590));
    CHECK(received==1 && elapsedMs>=735 && elapsedMs<800);
    CHECK(scriptedBack(tap,AppleHidUsbKbUsageKeyEnter,99999));
    CHECK(elapsedMs==2500);
    mapBroken=1;
    CHECK(scriptedBack(repeats,AppleHidUsbKbUsageKeyEnter,99999));
    CHECK(received==9 && elapsedMs==830);
    return 0;
}
