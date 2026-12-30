typedef unsigned char U8;
static int valid=1,hw=1,actual=1,writes=0,fail=0,flaky=0,versionCalls=0,external=0;
static int supported(void) {return hw;}
static int identity(U8 *v) {
    (void)v;
    if(++versionCalls==2 && external) actual=1-actual;
    return valid;
}
static int getByte(unsigned a,U8 *v) {
    if(a!=0x4e)return 0;
    *v=flaky ? (actual=1-actual) : actual;
    return 1;
}
static int sendByte(unsigned p,U8 cmd) {
    if (p!=0x104 || (cmd!=4&&cmd!=5)) {writes+=100;return 0;}
    writes++;
    if (fail==1)return 0;
    if (fail!=2)actual=cmd-4;
    if (fail==3)valid=0;
    return 1;
}
