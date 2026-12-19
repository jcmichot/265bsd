/* Cleared by startup with the other Language Card tables. */
#pragma bss-name ("TASKDATA")
#include "sys.h"
u8 serialSlot,clockSlot;

#pragma code-name ("INIT")
static void inventory(void){
    /* Optional MAME extension, op 6 fills only the drive size table. */
    memset(diskBlocks,0,20);
    diskBlocks[1]=swapStart+256u;
    if(*(u16*)0x8a0==0x5342 && *(u16*)0x8a2==0x3644){
        REG(0x42)=6;REG(0x43)=0x70;
        *(volatile u16*)0x44=0x2b2;
        REG(0x2fe)=255;REG(0x2ff)=0xb6;
        if(!REG(0x2fe))return;
    }
    diskBlocks[2]=1; /* Direct SmartPort fallback, capacity unknown. */
}
#include "cardscan.h"
/* Memory uses at most nine pages in the upper 8 KiB of bank 3.
 * Keep seven more pages for the process overlay. */
extern u8 extraReady;
static void primeServices(void){
    u8 i;
    /* CLOCK maps the other LC bank here. Never read the selector at D01C. */
    if(bankCount<5)return;
    for(i=0;i<7;i++){
        if(!io(1,swapStart-63+i,(void*)0x7600))return;
        auxblock(2,bankmap[3],0xb2+2*i,(void*)0x7600);
    }
    extraReady=1;
}
void scanHardware(void){
    u8 s;
    MOUSE_RATE=60;
    PREFERRED=0;
    inventory();
    primeServices();
    scanROMs();
    fdMask=diskROM;
    proDrive=128;
    memset((void*)0x2c8,255,14);
    serialSlot=clockSlot=0;
    for(s=0;s<14;s++)if(diskBlocks[0]&(1u<<s)){
        fdMask|=2<<(s/2); REG(0x2c8+s)=254;
    }
    for(s=1;s<=7;s++){
        if(serialROM&(1u<<s))serialSlot=s;
        if(clockROM&(1u<<s))clockSlot=s;
    }
}
void showCards(void){
    text("SSC "); if(serialSlot)number(serialSlot);else text("ABSENT"); if(rtcKind==3)text(" NO-SLOT CLOCK");
    else {text(" CLOCK SLOT ");if(clockSlot)number(clockSlot);else text("ABSENT");} emit(10);
}
#pragma code-name ("CODE")
u8 key(void) {
    u8 c;
    RTC->idle=1;
    for(;;) {
        c=REG(0xc000);
        if(c&128) {REG(0xc010)=0;RTC->idle=0;return c&127;}
        c=serget();
        if(c && c!=10){RTC->idle=0;return c;}
    }
}
