/* Back GNU writable logical pages with a private X allocation.
 * Clean pages are demand-loaded from the executable. No initial copy
 * to swap and no write-back of immutable pages. */
#include "mp.h"
#include "data.h"
#include <string.h>
typedef unsigned char byte;
#define ARG (*(volatile byte*)0x9f04)
#define WORD(i) (*(volatile unsigned*)(0x9f10+2*(i)))
extern byte __fastcall__ brk65(byte);
extern unsigned mp_current;
static unsigned first,handle;
static byte cache[512],modified[48],tag,dirty;

static unsigned memory(byte op){
    ARG=op;
    brk65(70);
    return WORD(5);
}
static int transfer(byte op,byte page){
    WORD(0)=handle;
    WORD(1)=(unsigned)cache;
    WORD(2)=sizeof(cache);
    WORD(3)=(unsigned)(page-80)<<9;
    WORD(4)=0;
    return memory(op)!=sizeof(cache);
}
unsigned data_init(unsigned first_bank){
    if(handle)return 0;
    first=first_bank;
    tag=dirty=0;
    memset(modified,0,sizeof(modified));
    WORD(0)=0x6000;
    WORD(1)=0;
    handle=memory(6);
    return handle;
}
int data_flush(void){
    if(!dirty)return 0;
    if(transfer(9,tag))return -1;
    modified[tag-80]=1;
    dirty=0;
    return 0;
}
byte *data_page(unsigned address,byte writing){
    byte page=address>>9;
    if(!handle||!page||(page>=64&&page<80)||(writing&&page<80))return 0;
    if(page!=tag){
        if(data_flush())return 0;
        tag=0;
        if(page>=80&&modified[page-80]){
            if(transfer(8,page))return 0;
        }else{
            if(mpmap16(first+(page>>2)))return 0;
            memcpy(cache,(byte*)0x9000+((unsigned)(page&3)<<9),512);
            if(mp_current!=0xffff&&mpmap16(mp_current))return 0;
        }
        tag=page;
    }
    if(writing)dirty=1;
    return cache+(address&511);
}
int data_close(void){
    if(!handle)return 0;
    WORD(0)=handle;
    if(memory(7))return -1;
    handle=0;
    return 0;
}
