// Fixed EC fan commands only. No raw EC transactions are exposed.
static unsigned be(const U8 *p){return (unsigned(p[0])<<8)|p[1];}
static bool allowed(const U8 *v,unsigned rpm){
    return rpm>=3500 && rpm<=9000 && rpm>=be(v+12) && rpm<=be(v+10);
}
static bool modeRequest(U8 cmd,U8 code){
    U8 f=255;
    if(!sendByte(0x104,cmd))return false;
    for(unsigned i=0;i<4;i++) {
        IOSleep(5);
        if(getFan(2,&f,1)&&f==code)return true;
    }
    return false;
}
static bool automatic(){
    U8 v[5]={};
    for(int i=0;i<3;i++){
        if(identity(v)&&getByte(0x4e,v+4)&&v[4]==0&&modeRequest(0x24,0))return true;
        IOSleep(10);
    }
    return false;
}
static bool setRPM(unsigned rpm){
    U8 verify[2]={},mode=0;
    if(!sendByte(0x104,0x13)||!sendByte(0x100,2)||!sendByte(0x100,4)
      ||!sendByte(0x100,2)||!sendByte(0x100,rpm>>8)||!sendByte(0x100,rpm&255))return false;
    IOSleep(5);
    if(!getFan(4,verify,2)||be(verify)!=rpm)return false;
    if(!sendByte(0x104,0x13)||!sendByte(0x100,2)||!sendByte(0x100,2)
      ||!sendByte(0x100,1)||!sendByte(0x100,1))return false;
    IOSleep(5);
    return getFan(2,&mode,1)&&mode==1;
}
