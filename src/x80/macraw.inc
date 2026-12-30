/* Socket zero is the only MACRAW socket on a W5100. Use the existing
 * 2 KiB ring layout. Refuse an occupied socket instead of stealing it. */
static u8 rawOpen(void){
    wizport=(volatile u8*)(0xc084+16u*(*os->monitor->slot));
    wizport[0]=1;
    if(rd(0x403)){wizport[0]=3;return 0;}
    wr(0x400,0x44);wr(0x402,255);
    if(commandW(1)&&rd(0x403)==0x42)return 1;
    commandW(16);wizport[0]=3;return 0;
}
static u8 rawSend(u16 n){
    u16 i,p=rd16(0x424);
    if(rd16(0x420)<n)return 0;
    for(i=0;i<n;i++)wr(0x4000+((p+i)&2047),frame[i]);
    wr16(0x424,p+n);wr(0x402,0x10);
    if(!commandW(32))return 0;
    metrics->netTx+=n;
    return 1;
}
static u16 rawRecv(void){
    u16 i,p,n,a=rd16(0x426);
    if(a<2||a!=rd16(0x426))return 0;
    p=rd16(0x428);
    n=((u16)rxByte(p)<<8)|rxByte(p+1);
    if(n<2||n>a)return 0;
    if(n<=sizeof frame+2)for(i=2;i<n;i++)frame[i-2]=rxByte(p+i);
    wr16(0x428,p+n);commandW(64);
    if(n>sizeof frame+2)return 0;
    metrics->netRx+=n-2;
    return n-2;
}
