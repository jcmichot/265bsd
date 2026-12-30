/* Interface Ethernet CS8900A en slot 5, profil MAME. */
typedef unsigned char u8;
typedef unsigned int u16;
#define io ((volatile u8 *)0xc0d0)
#define command (*(volatile u8 *)0x9e00)
#define length (*(volatile u16 *)0x9e02)
#define frame ((u8 *)0xa000)
#define mac ((u8 *)0x9e04)
static void out16(u8 port,u16 value){
    io[port]=value;
    io[port+1]=value>>8;
}
static u16 readPP(u16 address){
    out16(10,address);
    u8 lo=io[12];
    return lo|((u16)io[13]<<8);
}
static void writePP(u16 address,u16 value){
    out16(10,address);
    out16(12,value);
}
void service(void){
    u16 i,n;
    switch(command){
    case 1:
        if(readPP(0)!=0x630e || (readPP(2)&0xe0ff)) break;
        for(i=0;i<6;i+=2)
            writePP(0x158+i,mac[i]|((u16)mac[i+1]<<8));
        writePP(0x104,0xd00);
        writePP(0x112,0xc0);
        command=0;
        return;
    case 2:
        n=length;
        if(n<14 || n>1514) break;
        u16 wire=n<60?60:(n+1)&0xfffe;
        out16(4,0xc0);
        out16(6,wire);
        if(!(readPP(0x138)&0x100)){command=0xfe;return;}
        /* Paired ports avoid recalculating the parity of every byte. */
        const u8 *src=frame;
        u16 words=n>>1;
        while(words--){
            io[0]=*src++;
            io[1]=*src++;
        }
        if(n&1){ io[0]=*src; io[1]=0; }
        for(i=(n+1)&0xfffe;i<wire;i+=2){io[0]=0;io[1]=0;}
        command=0;
        return;
    case 3:
        if(!(readPP(0x124)&0x100)){command=0xfe;return;}
        /* Ordre du modèle MAME WIP1 pour statut et longueur. */
        u8 status=io[1];
        (void)io[0];
        u8 hi=io[1];
        n=((u16)hi<<8)|io[0];
        if(!(status&1)||n<14||n>1514){
            writePP(0x102,readPP(0x102)|0x40); /* Skip_1 */
            break;
        }
        u8 *dst=frame;
        words=n>>1;
        while(words--){
            *dst++=io[0];
            *dst++=io[1];
        }
        if(n&1)*dst=io[0];
        length=n;
        command=0;
        return;
    }
    command=0xff;
}
