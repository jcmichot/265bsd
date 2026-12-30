#include "mp.h"
#include "data.h"
#include <string.h>
typedef unsigned char byte;
extern byte putfd(void);
unsigned mp_current=0xffff;
static int check(void){
    byte i,*p;
    unsigned addr;
    if(!data_init(0))return 1;
    if(data_page(0,0)||data_page(0x8000,0)||data_page(0x200,1))return 2;
    for(i=1;i<128;i++){
        if(i>=64&&i<80)continue;
        addr=(unsigned)i<<9;
        p=data_page(addr,0);
        if(!p||mpmap(i>>2))return 3;
        if(memcmp((byte*)0x9000+((unsigned)(i&3)<<9),p,512))return 4;
        if(i>=80){
            p=data_page(addr+511,1);
            if(!p)return 5;
            *p=i;
        }
    }
    if(data_flush())return 6;
    for(i=128;i-->80;){
        p=data_page(((unsigned)i<<9)+511,0);
        if(!p||*p!=i)return 7;
    }
    if(data_close())return 8;
    return 0;
}
int entry(void){
    int result=check();
    char msg[]="Data OK\n";
    if(result){msg[5]='0'+result;msg[6]='!';}
    memcpy((void*)0x9f80,msg,8);
    *(byte*)0x9f04=1;
    *(byte*)0x9f05=8;
    putfd();
    return result;
}
