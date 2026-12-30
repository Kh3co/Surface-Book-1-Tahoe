// Only PMC2 version, operating mode and fan telemetry on SB1 EC 90.2226.256.
// No address or command is taken from user space. No PWM or thermal writes.
typedef unsigned char U8;
static U8 rPort(unsigned short p){ U8 v;__asm__ volatile("inb %w1,%0":"=a"(v):"Nd"(p):"memory");return v;}
static void wPort(unsigned short p,U8 v){__asm__ volatile("outb %0,%w1"::"a"(v),"Nd"(p):"memory");}
static int waitPort(U8 mask,U8 value){
    for(int i=0;i<500;i++){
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
static int identity(U8 *v) {
    for(int i=0;i<4;i++)if(!getByte(0x100+i,v+i))return 0;
    return v[0]==0 && v[1]==0xc9 && v[2]==0xa2 && v[3]==0x16;
}

