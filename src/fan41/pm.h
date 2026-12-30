// Only PMC2 version, operating mode and fan telemetry on SB1 EC 90.2226.256.
// No address or command is taken from user space. No PWM or thermal writes.
typedef unsigned char U8;
static U8 rPort(unsigned short p){ U8 v;__asm__ volatile("inb %w1,%0":"=a"(v):"Nd"(p):"memory");return v;}
static void wPort(unsigned short p,U8 v){__asm__ volatile("outb %0,%w1"::"a"(v),"Nd"(p):"memory");}
static int waitPort(U8 mask,U8 value){
    for(int i=0;i<900;i++){
        U8 s=rPort(0x104);
        if(s==255)return 0;
        if((s&mask)==value)return 1;
        micro(10);
    }
    return 0;
}
static int sendByte(unsigned short p,U8 v){
    if(!waitPort(3,0))return 0;
    wPort(p,v);
    micro(10);
    return 1;
}
static int recvByte(U8 *v){
    if(!waitPort(1,1))return 0;
    *v=rPort(0x100); micro(5); return 1;
}
static int getByte(unsigned addr,U8 *v){
    return sendByte(0x104,0x10) && sendByte(0x100,addr>>8) && sendByte(0x100,addr)
       && recvByte(v) && waitPort(3,0);
}
static int getFan(U8 i,U8 *v,U8 want){
    U8 size;
    if(!sendByte(0x104,0x12)||!sendByte(0x100,2)||!sendByte(0x100,i)||!recvByte(&size))return 0;
    if(size>4)return 0;
    U8 tmp[4];
    for(int n=0;n<size;n++) if(!recvByte(&tmp[n]))return 0;
    if(size!=want||!waitPort(3,0))return 0;
    for(int n=0;n<size;n++)v[n]=tmp[n];
    return 1;
}
// Begin only at transaction boundaries, under the driver mutex. A reply
// arriving after a timed-out read can keep OBF set indefinitely. Wait for
// idle IBF and persistent OBF before discarding at most one short packet.
static bool beginPacket(){
    U8 s=rPort(0x104);
    if(s==255)return false;
    if(!(s&3))return true;
    IOSleep(6);
    for(int i=0;i<6;i++){
        s=rPort(0x104);
        if(s==255 || (s&2))return false;
        if(!(s&1))return true;
        (void)rPort(0x100);micro(100);
    }
    return waitPort(3,0);
}
static int identity(U8 *v) {
    if(!beginPacket())return 0;
    for(int i=0;i<4;i++)if(!getByte(0x100+i,v+i))return 0;
    return v[0]==0 && v[1]==0xc9 && v[2]==0xa2 && v[3]==0x16;
}
static int sample(U8 *v){
    return identity(v)&&getByte(0x4e,v+4)&&v[4]<=1&&getFan(2,v+5,1)&&v[5]<=3
      &&getFan(3,v+6,2)&&getFan(22,v+8,2)&&getFan(7,v+10,2)&&getFan(8,v+12,2);
}
static int goCustomer(void){
    U8 m=255;
    for(int n=0;n<3;n++){
        if(sendByte(0x104,5)){
            micro(1000);
            if(getByte(0x4e,&m)&&m==1)return 1;
        }
        micro(1000);
    }
    return 0;
}

