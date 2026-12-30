/* W5100 socket zero. Use non-incrementing indirect access: indexed
 * writes have a dummy bus read on this CPU. Never reset other sockets. */
static volatile u8 *wizport;
static void selectReg(u16 a){wizport[1]=a>>8;wizport[2]=a;}
static u8 rd(u16 a){selectReg(a);return wizport[3];}
static void wr(u16 a,u8 v){selectReg(a);wizport[3]=v;}
static u16 rd16(u16 a){u16 hi=rd(a);return (hi<<8)|rd(a+1);}
static void wr16(u16 a,u16 v){wr(a,v>>8);wr(a+1,v);}
static u8 commandW(u8 v){
    u16 count=4096;
    wr(0x401,v);
    while(rd(0x401))if(!--count)return 0;
    return 1;
}
#ifndef ICMP_TOOLS
static void addressW(u8 *addr){
    u8 i;
    for(i=0;i<4;i++){
        wr(1+i,gateway[i]);wr(5+i,maskip[i]);wr(15+i,addr[i]);
    }
}
static u8 openW(void){
    u8 i;
    wizport=(volatile u8*)(0xc084+16u*(*os->monitor->slot));
    wizport[0]=1;
    if(rd(0x403))return 0;
    for(i=0;i<6;i++)wr(9+i,macaddr[i]);
    wr(0x400,2);wr16(0x404,68);wr(0x402,255);
    return commandW(1)&&rd(0x403)==0x22;
}
static u8 sendW(void){
    u16 i,p=rd16(0x424);
    for(i=0;i<4;i++)wr(0x40c+i,host[i]);
    wr16(0x410,67);
    if(rd16(0x420)<300)return 0;
    for(i=0;i<300;i++)wr(0x4000+((p+i)&2047),body[i]);
    wr16(0x424,p+300);
    return commandW(32);
}
#endif
static u8 rxByte(u16 p){return rd(0x6000+(p&2047));}
#ifndef ICMP_TOOLS
static u16 receiveW(void){
    u16 p,n,i,available=rd16(0x426);
    if(available<8||available!=rd16(0x426))return 0;
    p=rd16(0x428);
    n=((u16)rxByte(p+6)<<8)|rxByte(p+7);
    if(n>available-8)return 0;
    if(rxByte(p+4)||rxByte(p+5)!=67||n>1400){
        wr16(0x428,p+8+n);commandW(64);return 0;
    }
    for(i=0;i<n;i++)body[i]=rxByte(p+8+i);
    wr16(0x428,p+8+n);commandW(64);
    return n;
}

#endif
