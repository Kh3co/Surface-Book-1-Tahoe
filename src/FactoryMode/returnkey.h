#include <Protocol/AppleKeyMapAggregator.h>

static EFI_GUID keyMapId=APPLE_KEY_MAP_AGGREGATOR_PROTOCOL_GUID;

static int returnDown(APPLE_KEY_MAP_AGGREGATOR_PROTOCOL *map){
    APPLE_KEY_CODE keys[32];
    APPLE_MODIFIER_MAP modifiers=0;
    UINTN n=sizeof(keys)/sizeof(keys[0]);
    if(!map || !map->GetKeyStrokes ||
       EFI_ERROR(map->GetKeyStrokes(map,&modifiers,&n,keys)) ||
       n>sizeof(keys)/sizeof(keys[0]))return 0;
    for(UINTN i=0;i<n;i++){
        if(keys[i]==AppleHidUsbKbUsageKeyEnter ||
           keys[i]==AppleHidUsbKbUsageKeyPadEnter ||
           keys[i]==AppleHidUsbKbUsageKeyReturn)return 1;
    }
    return 0;
}

// KeySupport feeds the text queue and the Apple key map independently.
// Its map can forget a held key before the first firmware typematic event.
// Keep Back visible across that gap; never install a hook in the parent picker.
static void settleBackKey(void){
    APPLE_KEY_MAP_AGGREGATOR_PROTOCOL *map=NULL;
    if(!bs->Stall)return;
    if(bs->LocateProtocol &&
       EFI_ERROR(bs->LocateProtocol(&keyMapId,NULL,(VOID **)&map)))map=NULL;
    enum { TICK_MS=5, INITIAL_MS=520, QUIET_MS=150, LIMIT_MS=2500 };
    unsigned quiet=0;
    for(unsigned elapsed=TICK_MS;elapsed<=LIMIT_MS;elapsed+=TICK_MS){
        micro(TICK_MS*1000);
        int active=returnDown(map);
        for(unsigned n=0;n<16;n++){
            EFI_INPUT_KEY key={0,0};
            if(EFI_ERROR(in->ReadKeyStroke(in,&key)))break;
            if(key.UnicodeChar==CHAR_CARRIAGE_RETURN || key.UnicodeChar==CHAR_LINEFEED)
                active=1;
        }
        quiet=active?0:quiet+TICK_MS;
        if(elapsed>=INITIAL_MS && quiet>=QUIET_MS)break;
    }
}
