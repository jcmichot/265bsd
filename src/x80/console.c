/* Explicitly switch the system console. Never start a remote login listener. */
#include "lib.h"
#define COL REG(0xe063)
#define ROW REG(0xe064)
#define PORT REG(0xe067)
#define VID REG(0xe06f)
#define SOCK 0x700
static const Monitor *mon;
static volatile u8 *ports;
static const char *names[]={"apple80","ultraterm","serial","telnet"};
static void writeReg(u16 a,u8 value){
    ports[5]=a>>8;ports[6]=a;ports[7]=value;
}
static u8 command(u8 code){
    u16 t=12000;
    writeReg(SOCK+1,code);
    while(--t)if(!mon->regread(SOCK+1))return 1;
    return 0;
}
static u8 connectTTY(char *host,char *service){
    u8 peer[4],i;
    u16 t=30000;
    char *end;
    u32 port=strtoul(service,&end,10),n;
    if(*end||!port||port>65535)return 0;
    for(i=0;i<4;i++){
        n=strtoul(host,&end,10);
        if(n>255||end==host||*end!=(i==3?0:'.'))return 0;
        peer[i]=n;
        if(i!=3)host=end+1;
    }
    if(!*mon->slot)return 0;
    ports=(volatile u8*)(0xc080+16u*(*mon->slot));
    if((ports[4]&3)!=3||mon->regread(0x1a)!=0x55||mon->regread(0x1b)!=0x55)return 0;
    if(!command(16))return 0;
    writeReg(SOCK,1);writeReg(SOCK+2,255);
    writeReg(SOCK+4,0xc1);writeReg(SOCK+5,23);
    if(!command(1))return 0;
    for(i=0;i<4;i++)writeReg(SOCK+12+i,peer[i]);
    writeReg(SOCK+16,port>>8);writeReg(SOCK+17,port);
    if(command(4))while(--t)if(mon->regread(SOCK+3)==0x17)return 1;
    command(16);return 0;
}
static void video(u8 slot){
    /* 6845, 132 displayed cells, 15 scanlines, 4 KiB circular screen. */
    static const u8 timing[]={0xca,132,0x98,0x4d,31,5,24,28,3,14,0x20,12,0,0,0,0};
    u8 i;
    ports=(volatile u8*)(0xc080+16u*slot);
    ports[2]=0x70;ports[3]=0x80;
    for(i=0;i<sizeof(timing);i++){ports[0]=i;ports[1]=timing[i];}
}
static u8 dimension(char *s,u8 min,u8 max){
    char *end;
    u32 value=strtoul(s,&end,10);
    return *end||value<min||value>max?0:value;
}
int program(int argc,char **argv){
    u8 mode,prev,s=0,w=80,h=24,i;
    mon=os->monitor;
    prev=*mon->tty;
    if(argc>1){
        for(mode=0;mode<4;mode++)if(!strcmp(names[mode],argv[1]))break;
        if(!strcmp(argv[1],"local"))mode=0;
        if(mode>3)goto usage;
        i=mode==3?4:2;
        if(mode>=2&&argc==i+2){
            w=dimension(argv[i],40,132);
            h=dimension(argv[i+1],12,60);
            if(!w||!h)goto usage;
        }else if(argc!=i)goto usage;
        if(mode&&!REG(0xe06e)){puts80("console: driver unavailable");return 1;}
        if(mode==1){
            s=VID;
            if(!s){puts80("console: no UltraTerm");return 1;}
            w=132;video(s);
        }
        if(mode==2){
            s=*mon->serial;
            if(!s){puts80("console: no SSC");return 1;}
            ports=(volatile u8*)(0xc080+16u*s);
            ports[9]=0;ports[11]=0x1e;ports[10]=0x0b;
        }
        if(mode==3){
            if(prev==3||!connectTTY(argv[2],argv[3])){
                puts80("console: configure W5100 and check peer");return 1;
            }
            s=*mon->slot;
        }
        if(prev==3){
            ports=(volatile u8*)(0xc080+PORT);
            command(16);
        }
        if(prev==1&&mode!=1)REG(0xc082+PORT)=0;
        *mon->tty=mode;
        COL=w;ROW=h;PORT=s<<4;
        REG(0xe06c)=REG(0xe06d)=0;
        if(mode)putchar(12);
        else if(prev)putchar(10);
    }
    outs(names[*mon->tty]);putchar(' ');dec80(COL,1);putchar('x');dec80(ROW,1);
    putchar(10);return 0;
usage:
    puts80("console [apple80|ultraterm|serial [cols rows]|telnet IPv4 port [cols rows]]");
    return 2;
}
