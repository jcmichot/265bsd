/* POSIX cksum, with a cancellation point between input chunks.
 * Preserve the key until the foreground command can consume it. */
#include "v7input.h"
static u32 table[256],crc;
static u8 input[512];

static void initCRC(void){
    u16 i;
    u8 bit;
    for(i=0;i<256;i++){
        u32 value=(u32)i<<24;
        for(bit=0;bit<8;bit++)
            value=(value<<1)^((value&0x80000000UL)?0x04c11db7UL:0UL);
        table[i]=value;
    }
}
static void feed(u8 byte){
    /* Read the high byte before shifting. cc65 shares the high-word scratch. */
    u8 index=((const u8*)&crc)[3]^byte;
    crc=(crc<<8)^table[index];
}
/* A network mount swaps in its own code at the same address as
 * the command. Do not let the timer snapshot that temporary code.
 * The VIA and network IRQs themselves remain enabled. */
#define COMMAND_SP REG(0x197a)
static int checksum(char *name){
    u8 saved;
    int i,n;
    u32 count;
    crc=0;
    source=available=indexIn=0;
    position=limit=0;
    REG(0x1e81)=0;
    saved=COMMAND_SP;
    COMMAND_SP=0;
    n=openInput(name);
    COMMAND_SP=saved;
    if(!n)return REG(0x1e81)?2:1;
    while(position<limit){
        if(REG(0xc000)==0x83)return 1;
        saved=COMMAND_SP;
        COMMAND_SP=0;
        n=readInput(input,sizeof input);
        COMMAND_SP=saved;
        if(n<=0)return 1;
        for(i=0;i<n;i++){
            if(!(i&63) && REG(0xc000)==0x83)return 1;
            feed(input[i]);
        }
    }
    for(count=position;count;count>>=8)feed((u8)count);
    dec80(~crc,1);putchar(' ');dec80(position,1);
    if(name){putchar(' ');outs(name);}
    putchar(10);
    return 0;
}
int program(int argc,char **argv){
    int i=1,bad=0,rc;
    char *name;
    initCRC();
    do{
        name=i<argc && strcmp(argv[i],"-")?argv[i]:0;
        rc=checksum(name);
        if(rc==2){bad=1;continue;}
        if(rc){
            if(REG(0xc000)==0x83){
                REG(0xc010)=0;
                puts80("^C");
                return 130;
            }
            outs(name?name:"stdin");puts80(": read error");
            bad=1;
        }
    }while(++i<argc);
    return bad;
}
