#include "aplscreen.h"
#define SECTOR ((u8*)0xba00)
static u8 fetchPage(u16 block){
    u8 frame,bank;
    if(JOB->move){
        JOB->move(0x102+2*(block-JOB->guest));
        return 1;
    }
    if(!JOB->inRAM)return os->block(1,block,SECTOR);
    frame=block-JOB->host;
    bank=2+frame/15;
    if(bank>=8)bank++;
    os->aux(1,os->monitor->bankmap[bank],2+2*(frame%15),SECTOR);
    return 1;
}
/* The first byte of a BAS file is at $0801, one past a sector boundary. */
static u8 programBlock(u16 page,u8 *dst,u16 n){
    u16 block=JOB->guest+3+page;
    if(JOB->address){
        screenRead(JOB->address+512*page,dst,n);
        return 1;
    }
    if(!fetchPage(block))return 0;
    memcpy(dst,SECTOR+1,n==512?511:n);
    if(n==512){
        if(!fetchPage(block+1))return 0;
        dst[511]=SECTOR[0];
    }
    return 1;
}
