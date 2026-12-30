#ifdef BSD65_SOURCE_TREE
#include "../kernel-src/cardscan.h"
#else
#include "../cardscan.h"
#endif
/* Un bit par slot effectivement lu. Un slot exclu ne vaut pas un echec. */
static void slots(u8 mask){
    u8 i;
    u8 comma=0;
    for(i=1;i<=7;i++)if(mask&(1u<<i)){
        if(comma)emit(44);
        emit(48+i);comma=1;
    }
}
static void report(const char *label,u8 tried,u8 found){
    text(label);
    if(!tried){puts80(" not probed");return;}
    text(" tested [");slots(tried);text("] ");
    if(!found){puts80("not found");return;}
    text("found slot ");slots(found);emit(10);
}
static int inventory(char *arg){
    const Monitor *k=os->monitor;
    u8 i;
#ifdef CARDS_BOOT
    u8 boot=!strcmp(arg,"-boot");
    if(*arg&&!boot){
        if(strcmp(arg,"probe")){puts80("usage: cards [-boot|probe]");return 2;}
#else
    if(*arg){
        if(strcmp(arg,"probe")){puts80("usage: cards [probe]");return 2;}
#endif
        scanROMs();
        k->m->refresh=11;
        return 0;
    }
#ifdef CARDS_BOOT
    if(boot)emit(10);
    else
#endif
    puts80(k->m->refresh==2?"Cards: new scan (clock driver unchanged)":"Cards: last scan");
    text("Boot controller: found slot ");number(REG(0x883)>>4);emit(10);
    text("Auxiliary RAM: ");number(*os->banks);text(*os->banks==1?" bank, total ":" banks, total ");
    number(64u*(1+*os->banks));puts80(" KiB");
    report("Videx UltraTerm",romTest,REG(0xe06f)?1u<<REG(0xe06f):0);
    if(!serialROM)report("Super Serial Card (SSC)",romTest,0);
    if(!clockROM)report("ThunderClock / TimeMaster ROM",romTest,0);
    for(i=1;i<=7;i++){
        u8 bit=1u<<i;
        if(serialROM&bit)report("Super Serial Card (SSC)",romTest,bit);
        if(clockROM&bit){
            const char *label="Clock ROM (not selected)";
            if(i==*k->clock)label=rtcKind==1?"TimeMaster II H.O.":
                rtcKind==2?"ThunderClock":"Clock ROM (unreadable)";
            report(label,romTest,bit);
        }
    }
    if(rtcKind==1||rtcKind==2)puts80("No-Slot Clock: not probed (slot clock active)");
    else puts80(rtcKind==3?"No-Slot Clock: found":"No-Slot Clock: not found");
    report("AppleMouse II",romTest,MOUSE_SLOT?1u<<MOUSE_SLOT:0);
    if(IRQ_TEST&16)puts80(IRQ_PASS&16?"Mouse VBL IRQ: verified":"Mouse VBL IRQ: failed");
    report("VIA 6522 at +00",VIA_TEST,VIA_FIRST);
    report("Mockingboard/Phasor",VIA_FIRST,VIA_PAIR & VIA_FIRST);
    if(PHASOR_MASK)report("Phasor native",VIA_TEST,PHASOR_MASK);
    if(IRQ_TEST&4)puts80(IRQ_PASS&4?"VIA T1 IRQ: verified":"VIA T1 IRQ: failed");
    if(IRQ_TEST&2)puts80(IRQ_PASS&2?"TimeMaster IRQ: verified":"TimeMaster IRQ: failed");
    if(IRQ_TEST&8)puts80(IRQ_PASS&8?"ThunderClock IRQ: verified":"ThunderClock IRQ: failed");
    if(RTC->active){
        text("Timer: ");text(EVENT_NAME);text(" slot ");
        number(EVENT_SLOT);
        text(" IRQ ");number(EVENT_RATE);puts80(" Hz");
        puts80(EVENT_KIND!=4?"Quantum 62.5 ms":MOUSE_RATE==50?"Quantum 60 ms":"Quantum 66.7 ms");
    }else puts80(RTC->started?
           "Timer: RTC polling, 1s resolution":"Timer: no continuous clock");
    if(!diskROM)report("Disk II",romTest,0);
    for(i=1;i<=7;i++)if(diskROM&(1u<<i)){
        report("Disk II",romTest,1u<<i);
    }
    report("Uthernet II W5100",wizTest,*k->slot?1u<<*k->slot:0);
    if(*k->slot)puts80("Uthernet CS8900A: not probed (W5100 found)");
#ifdef CARDS_BOOT
    else if(REG(0x68df))report("LANceGS",csTest,*os->cs?1u<<*os->cs:0);
#endif
    else report("Uthernet CS8900A",csTest,*os->cs?1u<<*os->cs:0);
    return 0;
}
