#import "Drawing.h"
#include <stdio.h>
#include <assert.h>
#import "Detach.h"
static NSString *const agentID=@"local.sb1.BookMonitor";
static NSString *agentFile(void){
    return [NSHomeDirectory() stringByAppendingPathComponent:@"Library/LaunchAgents/local.sb1.BookMonitor.plist"];
}
static BOOL isOurs(NSDictionary *config) {
    return [config[@"Label"] isEqualToString:agentID] &&
           [config[@"ProgramArguments"] isEqual:@[NSBundle.mainBundle.executablePath]];
}
static BOOL enableLogin(BOOL enable) {
    NSString *path=agentFile();
    NSFileManager *fm=NSFileManager.defaultManager;
    if ([fm fileExistsAtPath:path] && !isOurs([NSDictionary dictionaryWithContentsOfFile:path])) return NO;
    if (!enable) return [fm removeItemAtPath:path error:nil];
    if (![fm createDirectoryAtPath:path.stringByDeletingLastPathComponent withIntermediateDirectories:YES attributes:nil error:nil]) return NO;
    NSDictionary *plist=@{@"Label":agentID,@"LimitLoadToSessionType":@"Aqua",@"RunAtLoad":@YES,
        @"ProgramArguments":@[NSBundle.mainBundle.executablePath],@"KeepAlive":@NO};
    return [plist writeToFile:path atomically:YES];
}
static void report(Reading r) {
    printf("extended=%d external=%d charging=%d total=%d rows=%d\n",r.extended,r.external,r.charging,r.total,1+(r.extended&&r.base.present));
    Pack packs[]={r.screen,r.base};
    for(int k=0;k<2;k++) {
        Pack b=packs[k];
        printf("BAT%d present=%d valid=%d level=%d state=%d mW=%d mWh=%d mV=%d full=%d design=%d cycles=%d\n",
               1+k,b.present,b.valid,level(b),b.flags,b.rate,b.now,b.mv,b.full,b.design,b.cycles);
    }
    fflush(stdout);
}
static void test(void) {
    NSMutableArray *a=[@[@1,@3000,@39000,@8000,@(0x53423101),@31,@1,@3000,@9000,@8000,@15000,@19000,@777,@31,@0,@0,@30000,@8000,@50000,@51000,@0] mutableCopy];
    Reading r=parse(a,NO,NO,-1);
    assert(r.extended && r.total==60 && r.base.present && !r.charging);
    a[6]=@2; a[16]=@50000;
    r=parse(a,YES,NO,-1);
    assert(r.total==91 && level(r.screen)==60 && level(r.base)==100 && r.charging);
    a[13]=@11; r=parse(a,YES,NO,-1); assert(!r.base.present && r.total==60);
    a[8]=@0; r=parse(a,NO,NO,50);assert(level(r.screen)==0 && r.total==0);
    a[10]=@4294967295; r=parse(a,NO,NO,15);assert(!r.screen.valid && r.total==15 && level(r.screen)==-1);
    a[4]=@0;assert(!parse(a,NO,NO,50).extended);
    assert(!parse(@[@1,@2,@3,@4],NO,YES,74).extended);
    assert(parse(nil,NO,NO,-1).total==-1);
    puts("PASS status, charging, weighted level, detach, zero, unknown, old EFI");
}
