#define VIEW_ROWS (REG(0xe064)-8)
/* Supervision BSD65. Aucun compteur n'est mis à zéro par une lecture.
 * Les commandes appel s'exécutent dans le moniteur, hors de la table des PID. */
#include "lib.h"
static const Monitor *k;
static Metrics *m;
static u8 banks,capacity,valid,active,ready,waiting,stopped,zombie;
static u16 ram,disk,auxTasks;
static char *cmd;
static u8 full;
#define EQ(a,b) (!strcmp(a,b))
#define W(p) (*(u16*)(p))
#define newline() putchar(10)
static void field(const char *label,u32 n){outs(label);dec80(n,1);}
static u32 total;
static void sampleCPU(void){
    k->sample();
    total=RTC->snapUser+RTC->snapSys+RTC->snapIdle;
}
/* Pourcentages cumules, echelle reduite au besoin pour eviter le debordement. */
static u16 percent(u32 part){
    u32 all=total;
    while(all>42000000UL){all>>=1;part>>=1;}
    return all?part*100/all:0;
}
static void uptime(void){
    u8 i,n;
    if(!RTC->started){puts80("uptime N/A (no continuous clock)  load N/A");return;}
    field("Up ",RTC->last+(RTC->active?RTC->boot-RTC->started:0));outs(" s   load 1/5/15");
    for(i=0;i<3;i++){
        field(" ",RTC->load[i]>>16);putchar('.');
        n=((RTC->load[i]&65535)*100)>>16;
        if(n<10)putchar('0');dec80(n,1);
    }
    newline();
    if(!RTC->active){puts80("RTC polling  CPU% N/A");return;}
    field("CPU% user ",percent(RTC->snapUser));
    field(" system ",percent(RTC->snapSys));field(" idle ",percent(RTC->snapIdle));newline();
}
static void collect(void){
    u8 i;
    Process *p;
    if(RTC->started||RTC->active)sampleCPU();
    active=ready=waiting=stopped=zombie=valid=0;
    ram=disk=auxTasks=0;
    capacity=banks>=8?128:banks>=6?64:32;
    for(i=0;i<capacity;i++)if(k->tags[i])valid++;
    capacity-=8; /* AUX $5000..5fff est réservée à l’historique. */
    if(*k->reserved)capacity-=4;
    for(i=0;i<*k->capacity;i++){
        p=k->tasks+i;
        if(!p->state)continue;
        active++;
        if(p->state==2){zombie++;continue;}
        if(p->state==3)stopped++;
        else if(p->retry)waiting++;
        else ready++;
        if(k->mapped[i])auxTasks+=k->pages[i];
        if(banks>1+i||(i==(banks==1?1:banks-1)&&*os->loan==1))ram+=k->mapped[i]?1:k->pages[i]+1;
        else disk+=k->pages[i]+1;
    }
}
static const char *state(Process *p){
    if(p->state==2)return "ZOMBIE";
    if(p->state==3)return "STOP";
    return p->retry?"WAIT":"RUN";
}
static void location(u8 i){
    if(k->tasks[i].state==2)outs("-");
    else if(k->mapped[i])field("MAP",k->mapped[i]);
    else if(banks>1+i)field("AUX",k->bankmap[1+i]);
    else if(i==(banks==1?1:banks-1)&&*os->loan==1)outs("AUX0");
    else field("D",*os->swapBase+16*i);
}
#ifdef PROCESS_VIEW
/* Inspect a suspended image without mapping it into the running command.
 * The last image block holds the break, the context holds the stack mark. */
static void taskMemory(u8 i){
    u8 *buf=(u8*)0x7600;
    u8 page,aux=0,base=0;
    u16 brk,bytes;
    if(!k->native[i]||k->tasks[i].state==2||k->pages[i]!=15||k->mapped[i]){
        outs(" - - ");location(i);return;
    }
    if(i+1<banks){aux=k->bankmap[i+1];base=0x60;}
    else if(i==(banks==1?1:banks-1)&&*os->loan==1)base=0xa0;
    page=14;
    if(base)os->aux(1,aux,base+2*page,buf);
    else if(!os->block(1,*os->swapBase+16*i+page,buf)){
        outs(" ? ? disk");return;
    }
    brk=W(buf+0x1f0);
    bytes=0x8000u+k->tasks[i].bytes;
    field(" ",brk>=bytes&&brk<=0x9d00u?brk-bytes:0);
    field(" ",buf[0x1fa]);putchar(' ');location(i);
}
#endif
static void processes(u8 mode){
    u8 i,j,n,h,order[TASKS];
    Process *p;
    n=0;
    for(i=0;i<*k->capacity;i++)if(k->tasks[i].state){
        j=n++;
        while(mode=='t'&&j&&k->tasks[order[j-1]].turns<k->tasks[i].turns){
            order[j]=order[j-1];j--;
        }
        order[j]=i;
    }
    if(mode=='m')puts80("PID PPID STATE HEAP-B STACK-PEAK STORE CMD");
    else if(mode=='s')puts80("PID PPID STATE PENDING H-INT H-TERM H-USR1 H-USR2 CMD");
    else if(mode=='j')puts80("PID PPID STATE PGID TURNS CMD");
    else puts80("PID PPID STATE TURNS  BIN-B  SAVE-B  STORE  FD IRQ CPU% CMD");
#ifdef PROCESS_VIEW
    if(mode!='j'){
        for(i=0;i<3;i++)if(RTC->systemState[i]){
            dec80(i==2?RTC->consolePid:i,1);field(" ",RTC->systemParent[i]);
            outs(RTC->systemState[i]==2?" WAIT ":" SYS ");
            if(mode=='m')outs("- - MAIN ");
            else if(i==1)dec80(RTC->adopted,1);
            if(mode!='m'&&i==2)dec80(RTC->consoleStarts,1);
            puts80(!i?"kernel":i==1?" init":os->shell->mode?" bash":" sh");
        }
    }
#endif
    if(full&&mode=='t'){
        if(m->offset>=n)m->offset=0;
        if(n>m->offset+VIEW_ROWS)n=m->offset+VIEW_ROWS;
    }
    for(j=full&&mode=='t'?m->offset:0;j<n;j++){
        i=order[j];p=k->tasks+i;
        dec80(publicPid[i],1);field(" ",p->parent==255?1:p->parent?publicPid[p->parent-1]:RTC->consolePid);putchar(' ');outs(state(p));
        if(mode=='j')field(" ",os->groups[i]);
#ifdef PROCESS_VIEW
        if(mode=='m')taskMemory(i);
        else
#endif
        if(mode=='s'){
            dec80(p->pending,8);
            for(h=0;h<4;h++)dec80(p->handler[h],7);
        }else{
            field(" ",p->turns);
            if(mode!='j'){
                dec80(p->bytes,8);
                dec80(p->state==2?0:(k->pages[i]+1)*512u,8);
                outs("  ");location(i);
                {u8 f=0;for(h=0;h<8;h++)if(p->fd[h])f++;
                 dec80(f,4);}
                if(RTC->active){
                    u32 ticks=((u32)taskHigh[i]<<16)|p->irq;
                    field(" ",EVENT_KIND==4?(ticks>>10)*MOUSE_RATE+((ticks&1023)*MOUSE_RATE+512)/1024:ticks/EVENT_STEP);field(" ",percent(ticks));
                }else if(k->timer==1){field(" ",p->irq);outs(" N/A");}
                else outs(" N/A N/A");
            }
        }
        putchar(' ');puts80(p->name);
    }
    if(!active&&mode=='j')puts80("No scheduled tasks");
    if(mode=='t'){
        outs("Shell: ");outs(os->shell->mode?"bash":"sh");
        outs("  appel: ");outs(cmd);newline();uptime();
        field("Slots ",active);field("/",*k->capacity);field("  RAM saved B ",(u32)(ram+auxTasks)*512);
        field("  Disk B ",(u32)disk*512);newline();
    }
}
#ifdef PROCESS_VIEW
int program(int argc,char **argv){
    k=os->monitor;m=k->m;banks=*os->banks;cmd=argv[0];
    collect();
    processes(argc>1&&EQ(argv[1],"-m")?'m':argc>1&&EQ(argv[1],"-s")?'s':'l');
    return 0;
}
#else
static void memory(void){
    field("Physical KiB ",64u*(1+banks));field("  Main 64  AUX ",64u*banks);
    field("  Banks ",banks);newline();
    field("Kernel main B ",k->residentEnd-0x1000);field("  Free B ",0x6b00-k->residentEnd);newline();
    field("LC tables B ",k->lcEnd-0xe400);field("  LC free B ",0xffe0-k->lcEnd);newline();
    field("Cache blocks ",valid);field("/",capacity);field("  Bytes valid ",(u32)valid*512);newline();
    field("Task bytes AUX ",(u32)(ram+auxTasks)*512);field("  Disk ",(u32)disk*512);newline();
    /* Laisser la place aux deltas et au clavier en mode 24 lignes. */
    if(full&&m->view=='v')return;
    field("Bash context reserved B ",*k->reserved?2048:0);
    puts80("  X80 20 KiB (16 KiB legacy)");
}
static void io_stats(void){
    u32 all=(u32)*os->hitCount+*os->missCount;
    field("Disk reads ",m->reads);field("  writes ",m->writes);field("  errors ",m->errors);newline();
    field("Cache hits ",*os->hitCount);field("  misses ",*os->missCount);
    if(all){field("  hit% ",100UL*(*os->hitCount)/all);}
    if(*os->uncached)outs(" OFF");
    newline();
    field("V7 blocks ",W(k->super+4));field("  free ",W(k->super+420));
    field("  inodes free ",W(k->super+422));puts80(*os->locked?" RO":" RW");
}
static void irq_stats(void){
    outs("Timer ");outs(RTC->active?EVENT_NAME:k->timer==1?"VIA":RTC->started?"RTC polling":"off");
    if(RTC->active)field(" Hz ",EVENT_RATE);
    field("  IRQ ",RTC->active?RAW_IRQ:*k->irqTotal);field("  ticks ",*os->irq);newline();
    if(RTC->active){
        field("Timer slot ",EVENT_SLOT);field("  Unclaimed ",IRQ_OTHER);
        field("  Dispatch ",m->dispatches);newline();
    }
    if(MOUSE_SLOT&&(!full||m->view!='v')){
        field("AppleMouse II slot ",MOUSE_SLOT);
        outs(EVENT_KIND==4?" active":IRQ_TEST&16?" failed":" standby");newline();
    }
    if(rtcKind==3)outs("No-Slot Clock");else if(*k->clock)field("Clock slot ",*k->clock);else outs("Clock absent");
    if(*k->serial)field("  SSC ",*k->serial);else outs("  SSC absent");
    field("  Boot ",REG(0x883)>>4);newline();
}
static void vm(void){
    puts80("2.65BSD 0.27.39   Apple //e 65C02   cumulative counters");
    if(RTC->started||RTC->active)uptime();
    memory();
    field("Run ",ready);field(" Wait ",waiting);field(" Stop ",stopped);field(" Zombie ",zombie);newline();
    field("Fork ",m->forks);field(" Loads ",m->launches);field(" appel ",m->x80);
    field(" Exit ",m->exits);field(" Signals ",m->signals);newline();
    field("Dispatch ",m->dispatches);field(" Bank runs ",*os->runs);field(" Relocations ",*os->relocs);newline();
    field("Context blocks ",*os->contexts);field(" RAM swaps ",*os->ramCount);
    field(" Disk swaps ",*os->diskCount);newline();
    field("AUX reads ",m->auxReads);field(" writes ",m->auxWrites);
    field(" KiB copied ",(m->auxReads+m->auxWrites)/2);newline();
    io_stats();irq_stats();
    if(*os->cs)field("CS8900A slot ",*os->cs);else if(*k->slot)field("W5100 slot ",*k->slot);else outs("W5100 ABSENT");field(" RX bytes ",m->netRx);field(" TX bytes ",m->netTx);newline();
}
static void bank_view(void){
    u8 i,j,last=m->offset+VIEW_ROWS;
    if(last>banks)last=banks;
    puts80("RAMWorks   ID  block copies   assignment / live PID");
    for(i=m->offset;i<last;i++){
        dec80(i,4);dec80(k->bankmap[i],9);
        dec80(m->transfers[k->bankmap[i]],13);outs("   ");
        j=i?i-1:(banks==1?1:banks-1);
        if(!i)outs("video/cache ");
        if(i&&i<=2&&banks>=3)outs("SH ");
        if(i>=5&&i<=7&&banks>i)outs("cache ");
        if(j<*k->capacity){
            if(k->tasks[j].state&&k->tasks[j].state!=2)field("pid ",publicPid[j]);
            else field("slot ",j+1);
        }
        newline();
    }
    puts80("512 B per copy.  +/- page");
}
static void network(void){
    u8 i,j,s;
    u16 base;
    if(*os->cs)field("CS8900A slot ",*os->cs);else if(*k->slot)field("W5100 slot ",*k->slot);else outs("W5100 ABSENT");
    field("  RX bytes ",m->netRx);field("  TX bytes ",m->netTx);newline();
    if(!*k->slot&&!*os->cs)return;
    outs("IPv4 ");
    for(j=0;j<4;j++){if(j)putchar('.');dec80(k->ip[j],1);}
    newline();
    if(*os->cs)return;
    puts80("Socket   status        local port    peer");
    for(i=0;i<4;i++){
        base=0x400+256u*i;s=k->regread(base+3);
        dec80(i,3);outs("      ");
        if(!s){puts80("CLOSED");continue;}
        if(s==0x17)outs("ESTABLISHED");
        else if(s==0x14)outs("LISTEN     ");
        else if(s==0x22)outs("UDP        ");
        else field("state ",s);
        dec80(((u16)k->regread(base+4)<<8)|k->regread(base+5),10);
        outs("       ");
        for(j=0;j<4;j++){
            if(j)putchar('.');
            dec80(k->regread(base+12+j),1);
        }
        field(":",((u16)k->regread(base+16)<<8)|k->regread(base+17));newline();
    }
}
#ifdef SYSCTL_VIEW
static const char *query;
static u8 found;
static void item(const char *name,u32 value){
    u8 len=strlen(query);
    if(len&&(strncmp(query,name,len)||(name[len]&&name[len]!='.')))return;
    outs(name);field(": ",value);newline();found=1;
}
/* Explicit audit only. Exclude startup, writable vectors and drivers
 * with self-modifying instructions. Return 2 for a disk read failure. */
static u8 textCheck(void){
    u8 page;
    for(page=0x12;page<0x4e;page+=2){
        if(!os->block(1,1026+(page-16)/2,(void*)0x7600))return 2;
        if(memcmp((void*)((u16)page<<8),(void*)0x7600,512))return 1;
    }
    return 0;
}
static int sysctl(const char *arg){
    if(EQ(arg,"kern.textcheck")){
        found=0;query=arg;item(arg,textCheck());return 0;
    }

    query=arg;if(EQ(arg,"-a"))query="";
    if(!*query||EQ(query,"kern")||EQ(query,"kern.osrelease")){
        puts80("kern.osrelease: 0.27.39");found=1;
    }
    item("vm.heap.calls",W(0xe0fc));item("vm.heap.corrupt",REG(0xe0f4));
    item("vm.heap.invalid",REG(0xe0f5));item("vm.heap.repeat",REG(0xe0f6));
    item("vm.heap.liveexit",REG(0xe0f7));item("vm.heap.badbuf",REG(0xe0f8));
    item("vm.heap.badhandle",REG(0xe0f9));item("vm.stack.faults",REG(0xe0fa));
    item("vm.stack.peak",REG(0xe0fb));
    item("kern.maxproc",*k->capacity);item("kern.nproc",active);
    item("kern.dispatches",m->dispatches);item("kern.signals",m->signals);
    item("kern.forks",m->forks);item("kern.foreground",m->x80);
    item("hw.physmem",65536UL*(1+banks));item("hw.auxbanks",banks);
    item("hw.timer",RTC->active?2:k->timer==1);item("hw.mouse",MOUSE_SLOT);item("hw.eventtimer",EVENT_KIND);item("hw.hz",RTC->active?EVENT_RATE:0);item("hw.irqother",IRQ_OTHER);item("hw.irq",RTC->active?RAW_IRQ:*k->irqTotal);
    if(RTC->started)item("kern.boottime",RTC->started);
    if(RTC->active||RTC->started)item("kern.uptime",RTC->last+(RTC->active?RTC->boot-RTC->started:0));
    if(RTC->active){
        item("cpu.user",RTC->snapUser);item("cpu.system",RTC->snapSys);item("cpu.idle",RTC->snapIdle);
    }
    item("vm.savedram",512UL*(ram+auxTasks));item("vm.saveddisk",512UL*disk);
    item("vm.cacheblocks",valid);item("vm.cachemax",capacity);
    item("vfs.reads",m->reads);item("vfs.writes",m->writes);item("vfs.errors",m->errors);
    item("net.rxbytes",m->netRx);item("net.txbytes",m->netTx);
    if(!found)puts80("sysctl: unknown or read-only");
    return !found;
}
int program(int argc,char **argv){
    k=os->monitor;m=k->m;banks=*os->banks;
    collect();
    return sysctl(argc>1?argv[1]:"-a");
}
#else
/* Zone de travail appel hors des overlays recharges entre deux mesures. */
typedef struct {u32 reads,writes,dispatches,irq,rx,tx;} Sample;
#define previous ((Sample *)0x7100)
static void sample(u8 first){
    if(!first){
        field("Delta read ",m->reads-previous->reads);
        field(" write ",m->writes-previous->writes);
        field(" dispatch ",m->dispatches-previous->dispatches);
        field(" IRQ ",(RTC->active?RAW_IRQ:*k->irqTotal)-previous->irq);newline();
        field("Delta RX ",m->netRx-previous->rx);field(" TX ",m->netTx-previous->tx);newline();
    }
    previous->reads=m->reads;previous->writes=m->writes;
    previous->dispatches=m->dispatches;previous->irq=RTC->active?RAW_IRQ:*k->irqTotal;
    previous->rx=m->netRx;previous->tx=m->netTx;
}
extern void delay50(void);
static u8 pollkey(void){
    u8 c=REG(0xc000);
    if(c&128){REG(0xc010)=0;return c&127;}
    return *k->tty?k->serialKey():0;
}
/* La bibliothèque écrit dans une table locale, jamais dans celle du noyau.
 * Les sorties simples et redirigées restent dans le flux normal. */
#define rowBuffer ((u8*)0x7240)
extern void emptyRow(void);
extern void __fastcall__ showRow(u8 row);
static Xapi display;
static u8 row,col;
static void __fastcall__ screenChar(u8 c){
    if(row>=REG(0xe064)-1)return;
    if(c==10){
        showRow(row++);
        emptyRow();col=0;
    }else if(col<REG(0xe063))rowBuffer[col++]=c|128;
}
static void screenText(const char *s){
    while(*s)screenChar(*s++);
}
static void finishScreen(void){
    if(col)screenChar(10);
    if(!*k->tty)*os->cursor=80u*row;
    while(row<REG(0xe064))showRow(row++);
}
static u8 live(void){
    u16 ticks;
    u32 start;
    u8 c,first=m->refresh!=2;
    full=(!first||m->remaining!=1)&&!*os->destination&&!*os->capture;
    if(full){
        display=*os;
        display.put=screenChar;display.print=screenText;
        os=&display;
    }
    for(;;){
        if(full){row=col=0;emptyRow();}
        collect();
        switch(m->view){
        case 'p':processes('t');break;
        case 'b':bank_view();break;
        case 'd':io_stats();break;
        case 'i':irq_stats();break;
        case 'n':network();break;
        case 'm':
            memory();
            field("Heap calls ",W(0xe0fc));field("  corrupt ",REG(0xe0f4));
            field("  invalid free/resize ",REG(0xe0f5));newline();
            field("Repeat free ",REG(0xe0f6));field("  exits with live heap ",REG(0xe0f7));newline();
            field("Bad buffer/path ",REG(0xe0f8));field("  bad handle ",REG(0xe0f9));newline();
            field("Stack faults ",REG(0xe0fa));field("  sampled peak B ",REG(0xe0fb));newline();
            break;
        default:vm();
        }
        sample(first);first=0;
        if(m->remaining==1){if(full)finishScreen();return 0;}
        if(m->remaining)m->remaining--;
        puts80("v vm  p ps  m mem  d disk  i irq  n net  b banks  +/- page  q quit");
        if(full)finishScreen();
        os->refresh();
        start=RTC->active?total:RTC->last;
        RTC->idle=1;
        for(ticks=20u*m->delay;ticks;){
            if(RTC->active){
                sampleCPU();
                if(total-start>=1024UL*m->delay)break;
            }else if(RTC->started){
                sampleCPU();
                if(RTC->last-start>=m->delay)break;
                if(++ticks>2000)break;
            }else ticks--;
            c=pollkey();
            if(c){
                if(c>='A'&&c<='Z')c+=32;
                if(c=='q'||c==3){RTC->idle=0;return 0;}
                if(strchr("vpmdinb",c)){m->view=c;m->offset=0;}
                if(c=='+'&&m->offset+VIEW_ROWS<(m->view=='p'?active:banks))m->offset+=VIEW_ROWS;
                if(c=='-'&&m->offset)m->offset=m->offset>VIEW_ROWS?m->offset-VIEW_ROWS:0;
                break;
            }
            if(!RTC->active)delay50();
        }
        RTC->idle=0;
        /* Le code du scheduler partage la fenetre de la commande. */
        if(*k->bg){m->refresh=1;return 0;}
    }
}
int program(int argc,char **argv){
    static const char *views[]={"-vmstat","-iostat","-irq","-banks","-netstat","-malloc"};
    u8 i,j,numeric=0;
    int n;
    char *arg;
    k=os->monitor;m=k->m;banks=*os->banks;
    cmd=strrchr(argv[0],'/');cmd=cmd?cmd+1:argv[0];
    if(m->refresh==2)return live();
    collect();


    if(EQ(cmd,"jobs")){processes('j');return 0;}
    if(EQ(cmd,"ps")){processes(argc>1&&EQ(argv[1],"-s")?'s':'l');return 0;}
    if(EQ(cmd,"free")){memory();return 0;}
    if(EQ(cmd,"netstat")){network();return 0;}
    m->view=EQ(cmd,"top")?'p':EQ(cmd,"iostat")?'d':'v';
    m->offset=0;m->delay=5;m->remaining=EQ(cmd,"vmstat")||EQ(cmd,"iostat");
    for(i=1;i<argc;i++){
        arg=argv[i];
        if(EQ(arg,"-1")||EQ(arg,"-b")){m->remaining=1;continue;}
        for(j=0;j<6;j++)if(EQ(arg,views[j]))break;
        if(j<6){m->view="vdibnm"[j];continue;}
        n=atoi(arg);
        if(n<1||n>255||numeric>1||(!numeric&&n>60)){
            puts80("usage: [view] [seconds 1..60 [count 1..255]] | -1");return 2;
        }
        if(!numeric++){m->delay=n;m->remaining=0;}
        else m->remaining=n;
    }
    if(*os->destination||*os->capture)m->remaining=1;
    return live();
}

#endif
#endif
