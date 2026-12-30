/* BSD65 disk journal. The monitor calls this overlay at a safe point,
 * never recursively from an interrupt or block I/O error handler. */
#include "lib.h"
#include "time95.h"
#define LOGFILE "/var/log/messages"
static char buffer[2048],prefixTime[32];
static u16 used;
static const Monitor *k;
static void add(const char *s){
    while(*s && used<sizeof(buffer))buffer[used++]=*s++;
}
static void decimal(u32 n,u8 width){
    char num[12];
    ultoa(n,num,10);
    while(strlen(num)<width){add("0");width--;}
    add(num);
}
/* Reuse the same UTC conversion as date. */
#undef putchar
#define putchar(ch) do {if(used<sizeof(buffer))buffer[used++]=(ch);}while(0)
#define dec80 decimal
#include "calendar.h"
#undef dec80
#undef putchar
#define putchar(ch) os->put(ch)
static void begin(const char *s){add(prefixTime);add(s);}
static void value(const char *s,u32 v){add(s);decimal(v,1);}
static void item(const char *s,u32 v){begin(s);decimal(v,1);add("\n");}
static void message(const char *s){begin(s);add("\n");}

static void hardware(void){
    u8 i;
    message("***BOOT*** 2.65BSD 0.27.39 Apple //e Enhanced 65C02");
    begin("memory: ");value("",64u*(1+*os->banks));value(" KiB, AUX banks ",*os->banks);
    value(", process slots ",*k->capacity);add("\n");
    item("boot: controller slot ",REG(0x883)>>4);
    for(i=1;i<=9;i++)if(diskBlocks[i]){
        begin("hd");decimal(i,1);
        if(i==2 && diskBlocks[i]==1)add(": capacity unknown");
        else {value(": ",diskBlocks[i]);add(" blocks x 512");}
        add(i==1?" root\n":" secondary\n");
    }
    for(i=1;i<=7;i++)if(fdMask&(1u<<i)){
        begin("Disk II 16-sector slot ");decimal(i,1);
        add(" drives 1,2 (media unchecked)\n");
    }
    message("V7 mounted /dev/hd1 on /");
    item("V7 /dev inode ",devDir);
    item("V7 free blocks ",*(u16*)(k->super+420));
    item("V7 free inodes ",*(u16*)(k->super+422));
    item("swap: first block ",*os->swapBase);
    if(REG(0xe06f))item("Videx UltraTerm slot ",REG(0xe06f));else message("Videx UltraTerm absent");
    if(*k->serial)item("SSC slot ",*k->serial);else message("SSC absent");
    if(rtcKind==3)message("No-Slot Clock DS1216");
    else if(rtcKind)item(rtcKind==1?"TimeMaster II H.O. slot ":"ThunderClock slot ",*k->clock);
    else message("clock unavailable");
    for(i=1;i<=7;i++)if(VIA_PAIR&(1u<<i))item((u8)(PHASOR_MASK&(1u<<i))?"Phasor native slot ":"Mockingboard/Phasor slot ",i);
    if(MOUSE_SLOT)item("AppleMouse II slot ",MOUSE_SLOT);
    if((IRQ_TEST&16)&&!(IRQ_PASS&16))message("AppleMouse VBL IRQ test failed");
    if((IRQ_TEST&4)&&!(IRQ_PASS&4))message("VIA T1 IRQ test failed");
    if((IRQ_TEST&2)&&!(IRQ_PASS&2))message("TimeMaster IRQ test failed");
    if((IRQ_TEST&8)&&!(IRQ_PASS&8))message("ThunderClock IRQ test failed");
    if(RTC->active){
        begin("timer: ");add(EVENT_NAME);value(" slot ",EVENT_SLOT);
        value(" IRQ ",EVENT_RATE);add(" Hz verified\n");
    }else message(RTC->started?"timer: RTC polling":"timer: off");
}
static int record(void){
    u8 flags=k->m->logFlags;
    u16 ino;
    u32 t;

    if(*os->locked)return 1;
    RTC->readWall=1;
    t=time(0);
    if(RTC->active && RTC->wall)t=RTC->wall+RTC->adjustment;
    if(t==0xffffffffUL)add("[clock unavailable]");
    else {calendar80(t,1);add(" UTC");}
    add(" ");
    memcpy(prefixTime,buffer,used);
    prefixTime[used]=0;
    used=0;
    if(flags&1)hardware();
    if(flags&17){
        if(*k->slot)item("Uthernet II W5100 slot ",*k->slot);
        else if(*os->cs)item("Uthernet CS8900A slot ",*os->cs);
        else message("W5100 absent, CS8900A absent");
    }
    if(flags&2){
        begin("disk error ");decimal(*os->error,1);value(" block ",*os->lastBlock);add("\n");
    }
    if(flags&4)item("signal ",k->m->lastSignal);
    if(flags&8)item("exit status ",k->m->lastExit);
    ino=vol->find(LOGFILE);
    if(!ino)ino=vol->create(LOGFILE,0);
    if(!ino || ino>8192 || (vol->mode(ino)&0170000)!=REGULAR ||
       vol->write(ino,vol->size(ino),buffer,used)!=used){
        puts80("dmesg: cannot append " LOGFILE);
        return 1;
    }
    return 0;
}
int program(int argc,char **argv){
    u16 ino,n,i;
    u32 pos,size;
    k=os->monitor;
    if(argc==2 && !strcmp(argv[1],"@") && k->m->logFlags)return record();
    if(argc!=1){puts80("usage: dmesg");return 2;}
    ino=vol->find(LOGFILE);
    if(!ino || ino==*os->destination){puts80("dmesg: cannot read " LOGFILE);return 1;}
    size=vol->size(ino);
    for(pos=0;pos<size;pos+=n){
        n=size-pos>512?512:(u16)(size-pos);
        if(vol->read(ino,pos,buffer,n)!=n)return 1;
        for(i=0;i<n;i++){
            if(REG(0xc000)==0x83){REG(0xc010)=0;return 130;}
            putchar(buffer[i]);
        }
        if(!*os->capture&&!*os->destination)os->refresh();
    }
    return 0;
}
