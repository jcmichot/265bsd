/*
 * 2.65BSD, expérimentation pour Apple //e Enhanced.
 * bmap (partie directe) et wc adaptés de Research UNIX V7.
 * Copyright(C) Caldera International Inc. 2001-2002. All rights reserved.
 * Conditions et exclusion de garantie dans LICENSE-Caldera.txt.
 */
#include "sys.h"
#include "monitor.h"
#pragma bss-name(push,"TASKDATA")
Metrics counters;
#pragma bss-name(pop)
#include <string.h>
extern u8 disk(void), banks(void);
extern void loadClock(void);
extern void install(void), run(void);
void __fastcall__ plot(u8 c);
void scroll(void);
u16 pos,output;
u32 writepos;
u8 failed;
u8 *sink,*pipein;
u16 pipeLen,sinkLen;
char line[160];
#pragma bss-name(push,"EXT")
char mountPath[46];
#pragma bss-name(pop)
u8 bankCount,maxproc,paging;
extern u8 bankmap[64];
extern void __fastcall__ storeaux(u8 bank);
extern void __fastcall__ loadaux(u8 bank);
u16 diskSwaps,ramSwaps;
extern u16 ticks;

extern char capture[];
#include "msg.inc"
static u8 mounted;
/* Le producteur garde sa fenêtre de 16 Kio pendant la pagination.
 * 255 = évacuer la sortie après q, 1 = pause avant le caractère suivant. */
#pragma code-name(push,"SH")
u8 pageTarget(char *s){
    if(!strncmp(s,"/bin/",5))s+=5;
    return !strcmp(s,"less")||!strcmp(s,"more");
}
#pragma code-name(pop)
u8 pipeBlock(u8 op,u8 *buf,u16 offset){
    u16 base=buf==(u8*)0xa00?64:159;
    return io(op,swapStart+base+PIPE_PAGE(offset),buf+256);
}
static void pageWait(void){
    u8 c,i;
    paging=0;
    text("--More--");flush();
    do c=key();while(c!=' '&&c!=13&&c!=10&&c!='q'&&c!='Q'&&c!=3&&c!=27);
    for(i=0;i<8;i++)emit(8);
    paging=c==' '?REG(0xe064)-1:(c==13||c==10)?2:255;
}
void __fastcall__ emit(u8 c) {
    if(sink && !output) {
        if(sinkLen<(sink==(u8*)capture?159:768)) sink[sinkLen++]=c;
        else if(sink==(u8*)capture||sinkLen>=PIPE_MAX) failed=1;
        else if(!failed){
            /* Ecrire la page pleine seulement si une autre commence. */
            if(PIPE_INDEX(sinkLen)==256&&!pipeBlock(2,sink,sinkLen-1))failed=1;
            else {sink[PIPE_INDEX(sinkLen)]=c;sinkLen++;}
        }
        return;
    }
    if(output) {
        if(!failed && fs->write(output,writepos,&c,1)!=1) failed=1;
        writepos++;
        return;
    }
    if(paging){
        if(paging==1)pageWait();
        if(paging==255)return;
        if(c==10||(c!=8&&(serial?REG(0xe065):pos%80)==REG(0xe063)-1))paging--;
    }
    if(serial){serput(c);return;}
    if(c==10) pos+=80-pos%80;
    else if(c==8) {
        if(pos){--pos;plot(0xa0);}
    } else {plot(c|128);pos++;}
    if(pos>=1920) {
        scroll();
        pos=23*80;
        
    }
}
void text(const char *s) { while(*s) emit(*s++); }
void number(u16 v) {
    if(v>=10) number(v/10);
    emit('0'+v%10);
}
static void launch(char *name,u8 pipeline);
#pragma bss-name(push,"SHELLSTATE")
static char history[160];
#pragma bss-name(pop)
extern void clearVideo(void);
/* $42..$47, convention des périphériques bloc ProDOS. */
/* Éviter les transferts non alignés, y compris pour le superbloc.
 * Les lectures de modules et de swap sont déjà alignées. */
#define DMA ((u8*)0x7600)
u8 driveError,readOnly;
extern u8 writing;
u16 errorBlock;
static u8 blockCommand(u8 op,u16 block,void *ptr) {
    if(op==1)counters.reads++;else counters.writes++;
    REG(0x42)=op;
    *(volatile u16*)0x44=(u16)ptr;
    *(volatile u16*)0x46=block;
    return disk();
}
u8 io(u8 op,u16 block,void *ptr) {
    u8 error;
    if(op==2) {
        if((second&&!writing)||readOnly)return 0;
        memcpy(DMA,ptr,512);
        error=blockCommand(2,block,DMA);
        if(!error&&(second||block<swapStart)) {
            /* Un pilote qui ignore une écriture peut pourtant rendre succès. */
            DMA[0]^=255;
            error=blockCommand(1,block,DMA);
            if(!error&&memcmp(ptr,DMA,512))error=0xfe;
        }
    } else {
        if(!((u16)ptr&255)&&(u16)ptr<0xc000u)error=blockCommand(1,block,ptr);
        else {
            error=blockCommand(1,block,DMA);
            if(!error)memcpy(ptr,DMA,512);
        }
    }
    if(!error)return 1;
    counters.errors++;counters.logFlags|=2;
    driveError=error;errorBlock=block;
    if(op==2){if(second)MKIND[MSLOT]=0;else readOnly=1;}
    output=0;failed=1;
    text("DISK ERROR ");number(error);text(" BLOCK ");number(block);emit(10);
    return 0;
}
/* Écritures V7 synchrones. Sous MAME vider également le flux hôte. */
u8 fsSync65(void){
    extern u8 super[];
    if(second||!io(1,1,DMA)||memcmp(DMA,super,512))return 255;
    if(!memcmp((void*)0x8a0,"BSD6",4)){
        REG(0x42)=3;REG(0x43)=0x70;
        REG(0x2fe)=255;REG(0x2ff)=0xb6;
        return REG(0x2fe);
    }
    return 0;
}
/* Modules liés à la même adresse. Seul le noyau change de module. */
static u8 active,shCached;
/* Le haut de deux banques additionnelles reste hors des quatre
 * emplacements de processus $2000..$9fff de chacune. */
static void shellCopy(u8 op) {
    u8 i;
    for(i=0;i<32;i++)
        auxblock(op,bankmap[1+i/16],0xa0+2*(i&15),(void*)(0x8000u+512u*i));
}

u8 overlay(u8 id) {
    u8 i;
    if(active==id) return 1;
    active=0;
    if(id==1&&shCached&&bankCount>=3){shellCopy(1);active=1;return 1;}
    /* Le premier chargement vient de /bin/sh. Les modules fixes
     * gardent une copie de secours et accélèrent les retours sur 128 Kio. */
    if(id==1&&!shCached){
        u16 ino=fs->find("/bin/sh");
        if(ino&&fs->size(ino)==16400UL&&
           fs->read(ino,16,(void*)0x8000,16384)==16384)goto loaded;
    }
    for(i=0;i<(id==3?10:id==2?4:id==8?20:OVL_SIZE);i++) {
        if(!io(1,swapStart-(OVL_COUNT+1-id)*OVL_SIZE+i,(void*)((id==8?(i<16?0xa000u:i<18?0x5200u:0x4700u):(id==1?0x8000u:0x8600u))+i*512u))) return 0;
    }
    if(id==1)for(i=0;i<11;i++)
        if(!io(1,swapStart-7*OVL_SIZE+10+i,(void*)(0xaa00u+i*512u)))return 0;
loaded:
    if(id==1){
        if(bankCount>=3)shellCopy(2);
        shCached=1;
    }
    active=id;
    return 1;
}
/* Les pointeurs indirects restent dans la page zéro principale. */
extern void __fastcall__ moveblock(u8 bank);
void auxblock(u8 op,u8 bank,u8 page,void *ptr) {
    *(u16*)0x70=op==1?(u16)page<<8:(u16)ptr;
    *(u16*)0x72=op==1?(u16)ptr:(u16)page<<8;
    if(op==1)counters.auxReads++;else counters.auxWrites++;
    counters.transfers[bank]++;
    REG(0x74)=op;
    moveblock(bank);
}
/* Only the scheduler uses GUARD. Preserve the overlapping shell state
 * once per invocation, never during a syscall or process switch. */
static void saveVars(u8 op) {
    auxblock(op,0,0x84,(void*)0x6b00);
    auxblock(op,0,0x86,(void*)0x6d00);
}
static void launch(char *name,u8 pipeline) {
    saveVars(2);
    if(overlay(8)) schedule(name,pipeline);
    saveVars(1);
    active=0;
}
/* Les grandes commandes cèdent le processeur hors des appels VFS.
 * PROC remplace $7200..75ff et $8000..bfff. Les piles restent sur
 * place pendant la passe, comme lors d'une commande lancée par sh.
 * Invalider le cache du shell avant de réutiliser ses deux banques. */
static u8 preserve(u8 op) {
    u8 i;
    void *p;
    if(bankCount>=3){
        shCached=0;
        shellCopy(op);
        auxblock(op,bankmap[1],0x10,(void*)0x7200);
        auxblock(op,bankmap[1],0x12,(void*)0x7400);
    }else{
        /* Sans redirection, les blocs des tubes sont disponibles. */
        for(i=0;i<34;i++){
            p=(void*)((i<2?0x7200u:0x7c00u)+512u*i);
            if(!io(op,swapStart+64+i,p))return 0;
        }
    }
    return 1;
}
static void cooperate(void){
    if(!background||output||sink||pipein||second)return;
    if(!preserve(2))return;
    launch(line,4);
    active=0;
    /* Ne jamais retourner dans une image partiellement restaurée. */
    if(!preserve(1)){text("RESTORE ERROR");for(;;){}}
    RTC->passes++;
}
static u8 eq(const char *s) { return !strcmp(line,s); }
/* Figer les compteurs avant de recharger /bin/time depuis le disque. */
#pragma code-name(push,"FD")
/* Ne jamais exporter de pointeur dans INIT, reutilise apres le boot. */
#pragma rodata-name(push,"FD")
static void legacyCards(void){text("/bin/cards\n");}
#pragma rodata-name(pop)
static void stopTime(void){
    if(timed->source==3){
        REG(0x42)=4;REG(0x43)=0x70;
        REG(0x2fe)=255;REG(0x2ff)=0xb6;
        if(REG(0x2fe))timed->source=0;
        timed->end=*(volatile u32*)0x2f0;
    }else sampleClock();
}
#pragma code-name(pop)
#include "x80/loader.inc"
#pragma code-name ("CODE")
#include "readline.inc"
#include "mpconsole.inc"
void execute(void) {
    char *arg=line;
    while(*arg && *arg!=' ') arg++;
    if(*arg) *arg++=0;
    /* Les commandes restent accessibles avec Caps Lock. */
    {
        char *p=line;
        while(*p) { if(*p>='A' && *p<='Z') *p+=32; p++; }
    }
    if(!*line) return;
    if(eq("cd")||eq("chdir")) {if(!chdir65(*arg?arg:"/")) failed=shfail(arg,BADDIR);}

    else if(eq("probe")) {if(overlay(2)) detect();}

    else if(eq("fg")||eq("bg")||eq("wait"))launch(arg,3);
    else if(eq("start"))launch(arg,5);
    else if(eq("run")) { char *a=strchr(arg,32); if(a)*a=0; if(!extended(arg,a?a+1:arg+strlen(arg))){if(a)*a=32; launch(arg,0);} }
    else if(eq("pipe")) { if(*arg) launch(arg,2); else launch("writer",1); }
    else if((eq("ls")||eq("cat"))&&(!strcmp(arg,"/net")||!strncmp(arg,"/net/",5))){
        char *request=(char*)0x7100;
        strcpy(request,"@");strcat(request,line);strcat(request," ");strcat(request,arg);
        if(!extended("/bin/nfs",request))failed=1;
    }
    else if(eq("halt")) { text("HALTED"); flush(); for(;;) {} }
    else if(extended(line,arg)){}
    else {
        /* Le moniteur a séparé le premier mot. Le chargeur reçoit
         * une ligne complète dans la RAM résidente. */
        if(*arg)arg[-1]=' ';
        launch(line,6);
    }
    if(!overlay(1)) {flush(); for(;;){}}
}
#pragma rodata-name ("RODATA")
#pragma code-name(push,"EARLY")
#pragma rodata-name(push,"EARLY")
/* The bank probe has finished using LC $D000. Install the selector
 * even on a base machine. Publish the cache only after both images
 * have been read successfully. A failed preload leaves disk I/O active. */
extern u8 cacheReady, memoryBlocks;
extern void installSelector(void);
static void primeMemory(void){
    u8 bank,i;
    installSelector();
    /* AUX0 is available on a base 128 KiB machine. */
    for(i=0;i<4;i++){
        if(!io(1,swapStart-84+i,DMA))return;
        auxblock(2,0,0x88+2*i,DMA);
    }
    REG(0xe06e)=1;
    if(bankCount<5)return;
    for(bank=3;bank<=4;bank++){
        for(i=0;i<(bank==3?memoryBlocks:15);i++){
            if(!io(1,swapStart-(bank==3?126:42)+i,DMA))return;
            auxblock(2,bankmap[bank],0xa0+2*i,DMA);
        }
    }
    cacheReady=1;
}
static void startup(void) {
    REG(0xc00d)=0;
    serial=0;clearVideo();
    install();
    signalTargets[TASKS]=0;
    memset((void*)0x200,0,0xb0);
    lastPid=7;
    memset((void*)0x6b00,0,1152);
    strcpy(vars[23],"PATH=/bin:/usr/bin:/usr/local/bin"); /* PATH must exist before /etc/rc. */
    memset(alarmFn,0,384);
    bankCount=banks();
    maxproc=bankCount<4?4:bankCount>TASKS?TASKS:bankCount;
    memset((void*)0xd100,0,0x2ee0);
    REG(0xe063)=80;REG(0xe064)=24;
    text("2.65BSD 0.25 APPLE2E 65C02\n");

    devDir=0;
    mounted=fs->mount();
    if(mounted)devDir=fs->find("/dev");
    if(!mounted) {text("ROOT ERROR\n");flush(); for(;;){}}
    primeMemory();
    if(!overlay(9))for(;;){}
    memcpy((void*)0xfa00,(void*)0xa600,0x5e0);
    memcpy((void*)0xe100,(void*)0xac00,722);
    loadClock();cards();clockInit();
    RTC->systemState[0]=1;
    RTC->systemState[1]=1;
    RTC->systemParent[2]=1;
    counters.refresh=11;
    if(overlay(2)) detect();
    counters.refresh=0;
    counters.logFlags=1;
}
#pragma code-name(pop)
#pragma rodata-name(pop)
int main(void){
    u8 i;
    for(i=0;i<6;i++)if(!io(1,1071+i,(void*)(0x8000u+512u*i)))for(;;){}
    startup();
    if(!extended("/bin/cards",""))text("cards?\n");
    /* init exécute rc une fois et supervise le shell de console. */
    if(fs->find("/etc/rc")){
        strcpy(line,"sh /etc/rc");
        interpret();
    }
    for(;;) {
        /* Only switch overlays outside IRQ, VFS and scheduler contexts. */
        if(counters.logFlags){
            extended("/bin/dmesg","@");
            counters.logFlags=0;
        }
        if(!overlay(3)){text("EDITOR I/O ERROR");break;}
        text(bash.mode?"bash$ ":"# "); input();
        failed=0;
        if(!bash.mode&&eq("exit")){
            RTC->systemState[2]=0;
            RTC->systemState[1]=1;
            continue;
        }
        RTC->systemState[2]=2;
        interpret();
        RTC->systemState[2]=1;
    }
    return 0;
}
