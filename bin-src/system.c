/* Utilitaires a.out sans adresse d'entrée dans le noyau. */
#include "io.h"
extern u8 query(void),sleepfd(void),closefd(void),pathop(void);

#if defined(CMD_clear)
int entry(void){
    FD=6;
    return query();
}
#elif defined(CMD_mem) || defined(CMD_ticks)
int entry(void){
    FD=5;
    if(query())return 1;
#ifdef CMD_mem
    number((u8)BUF[0]);text(" AUX BANKS / ");
    number(64u*(1+(u8)BUF[0]));puts65(" KIB");
#else
    text("IRQ ");number(*(u16*)(BUF+1));emit(10);
#endif
    flush();return 0;
}
#elif defined(CMD_sleep)
static u32 elapsed(void){
    FD=2;
    if(!query())error("clock unavailable");
    return *(u32*)BUF;
}
int entry(void){
    char *p=args;
    u16 left=0,part,limit;
    u32 start,now;
    u8 mode;
    while(*p){
        if(*p<'0'||*p>'9'||left>3276)error("usage: sleep 1..32767");
        left=10*left+(*p++-'0');
    }
    if(!left||left>32767)error("usage: sleep 1..32767");
    FD=2;mode=query();
    if(mode==2){
        /* wakeAt est signé modulo 65536, en unités de 1/128 s. */
        while(left){
            part=left>250?250:left;
            FD=part;
            if(sleepfd())return 1;
            left-=part;
        }
    }else{
        start=elapsed();
        /* Les sauts de plusieurs secondes sont possibles après un swap. */
        for(limit=0;;){
            now=elapsed();
            if(now-start>=left)break;
            if(now!=start){left-=now-start;start=now;limit=0;}
            if(++limit==60000)error("RTC stalled");
        }
    }
    return 0;
}
#elif defined(CMD_cp)
int entry(void){
    char *dst=split(args);
    u8 in,out,n,w;
    if(!*args||!*dst||strlen(dst)>47||strlen(args)>47)error("FILE ERROR");
    strcpy(PATH,args);FD=0;in=openfd();
    if(in==255)error("FILE ERROR");
    /* La création exclusive protège le fichier source et les cibles existantes. */
    strcpy(PATH,dst);FD=2;out=openfd();
    if(out==255)error("FILE ERROR");
    for(;;){
        FD=in;COUNT=128;n=getfd();
        if(!n)return 0;
        if(n>128)break;
        FD=out;COUNT=n;w=putfd();
        if(w!=n)break;
    }
    FD=out;closefd();
    strcpy(PATH,dst);FD=0;pathop();
    error("FILE ERROR");
    return 1;
}
#else
int entry(void){
#ifdef CMD_pwd
    FD=0;
    if(query())return 1;
    puts65(BUF);
#elif defined(CMD_size)
    if(!strncmp(args,"-A ",3)){
        u16 *h=(u16*)BUF;
        u8 fd=openfile(args+3,0);
        if(readbuf(fd)<16||h[0]!=0407)error("BAD A.OUT");
        puts65("text data bss syms reloc");
        number(h[1]);emit(' ');number(h[2]);emit(' ');number(h[3]);
        emit(' ');number(h[4]);emit(' ');number(h[6]);emit(10);
        flush();return 0;
    }
    if(strlen(args)>47)error("FILE ERROR");
    strcpy(PATH,args);FD=1;
    if(query())error("FILE ERROR");
    number(*(u32*)BUF);emit(10);
#elif defined(CMD_uname)
    puts65("2.65BSD 0.16.0-alpa APPLE2E 65C02");
#endif
    flush();return 0;
}
#endif
