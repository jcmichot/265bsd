/* Le moniteur appel et PROC partagent $8000..$BFFF. La commande et le
 * bilan precedent restent dans la zone de travail hors des deux images. */
#include "lib.h"
#define EQ(a,b) (!strcmp(a,b))
#define REQUEST ((char*)0x7100)
typedef struct {
    u32 start,read,write,dispatch,forks,loads;
    u16 hits,misses,blocks;
    u8 stage,source;
} Sample;
#define saved ((Sample*)0x71c0)
static const Monitor *k;
static Metrics *m;
static u8 src[512],dst[512];
static void field(const char *name,u32 n){outs(name);dec80(n,1);}
static u32 timestamp65(void){
    if(saved->source==3){
        REG(0x42)=4;REG(0x43)=0x70;
        REG(0x2fe)=255;REG(0x2ff)=0xb6;
        if(!REG(0x2fe))return *(volatile u32*)0x2f0;
        saved->source=0;
        return 0;
    }
    k->sample();
    if(saved->source==2)return RTC->snapUser+RTC->snapSys+RTC->snapIdle;
    return RTC->last;
}
static void init(void){
    saved->source=0;
    if(!memcmp((void*)0x8a0,"BSD6",4)){saved->source=3;timestamp65();}
    if(!saved->source)saved->source=RTC->active?2:RTC->started?1:0;
}
static void begin(void){
    saved->read=m->reads;saved->write=m->writes;
    saved->dispatch=m->dispatches;saved->blocks=*os->contexts;
    saved->forks=m->forks;saved->loads=m->launches;
    saved->hits=*os->hitCount;saved->misses=*os->missCount;
    saved->start=timestamp65();
}
/* Diviser avant de multiplier pour éviter le débordement à 70 min. */
static u32 milliseconds(u32 ticks){
    return (ticks/1024)*1000+((ticks%1024)*1000)/1024;
}
static void elapsed(const char *name){
    u32 n=timestamp65()-saved->start;
    outs(name);
    if(!saved->source)outs(" n/a");
    else if(saved->source==1){if(!n)outs(" <1s");else{field(" ",n);outs("s");}}
    else{
        if(saved->source==2)n=milliseconds(n);
        if(!n)outs(" <1ms");else{field(" ",n);outs("ms");}
    }
}
static void finish(const char *name){
    elapsed(name);
    field(" R",m->reads-saved->read);
    field(" W",m->writes-saved->write);
    field(" hit ",(u16)(*os->hitCount-saved->hits));
    field(" miss ",(u16)(*os->missCount-saved->misses));
    field(" ctx ",(u16)(*os->contexts-saved->blocks));
    field(" run ",m->dispatches-saved->dispatch);
    putchar(10);
}
static u8 diskTest(void){
    const char *path="/tmp/.bench65";
    u16 ino,i;
    u8 ok=1;
    if(vol->find(path)){puts80("benchmark: /tmp/.bench65 exists");return 0;}
    ino=vol->create(path,0);
    if(!ino)return 0;
    begin();
    for(i=0;i<8;i++){
        memset(src,65+i,512);
        if(vol->write(ino,512UL*i,src,512)!=512){ok=0;break;}
    }
    finish("V7 write 4K");
    begin();
    for(i=0;ok&&i<16;i++){
        memset(src,65+(i&7),512);
        if(vol->read(ino,512UL*(i&7),dst,512)!=512||memcmp(src,dst,512))ok=0;
    }
    finish("V7 read 8K");
    if(!vol->unlink(path,0))ok=0;
    return ok;
}
static u8 local(u8 readonly){
    u16 i;
    u8 b;
    field("BSD65 benchmark  KiB ",64u*(1+*os->banks));
    outs("  clock ");
    puts80(saved->source==3?"MAME":saved->source==2?"IRQ":saved->source?"RTC":"none");
    memset(src,0x55,512);
    begin();
    for(i=0;i<128;i++){src[0]=i;memcpy(dst,src,512);}
    finish("RAM copy 64K");
    if(memcmp(src,dst,512))return 0;
    begin();
    for(i=0;i<128;i++){
        b=k->bankmap[i%*os->banks];
        os->aux(1,b,0x60,dst);
    }
    finish("AUX read 64K");
    begin();
    for(i=0;i<32;i++)if(!os->block(1,1026+(i&15),dst))return 0;
    finish("disk read 16K");
    return readonly||diskTest();
}
/* La priorite regle la longueur du quantum, de 26 a 124 unites de 1/1024 s. */
static u8 quantum(int n){
    if(n<-20||n>19)return 0;
    if(n<0)return 64-3*n;
    return 64-2*n;
}
static int wrapper(const char *name,int argc,char **argv){
    int i=1,n=10;
    u8 q=0;
    if(m->refresh==2){
        RTC->nextQuantum=0;
        if(EQ(name,"time")){
            /* Keep timing diagnostics out of the child output stream. */
            u16 output = *os->destination;
            u8 *capture = *os->capture;
            *os->destination = 0;
            *os->capture = 0;
            /* Une RTC sans IRQ ne fournit que des secondes entieres.
             * Ne pas attribuer arbitrairement ce temps au noyau. */
            if(timed->source==2){
                u32 end=RTC->snapUser+RTC->snapSys+RTC->snapIdle;
                field("real ",milliseconds(end-timed->start));
                field("ms  user ",milliseconds(RTC->snapUser-timed->user));
                field("ms  sys ",milliseconds(RTC->snapSys-timed->sys));
                field("ms  [IRQ ",EVENT_RATE);outs(" Hz]");
            }else if(timed->source==3){
                field("real ",timed->end-timed->start);
                outs("ms  [MAME, no CPU IRQ]");
            }else if(timed->source==1){
                if(RTC->last==timed->start)outs("real <1s");
                else {field("real ",RTC->last-timed->start);outs("s");}
                outs("  [RTC 1s, no CPU IRQ]");
            }else outs("time: no usable clock");
            putchar(10);
            *os->destination = output;
            *os->capture = capture;
        }
        return 0;
    }
    if(EQ(name,"renice")){
        if(argc!=3)return 2;
        n=atoi(argv[2]);q=quantum(atoi(argv[1]));
        for(i=0;i<*k->capacity;i++)if(k->tasks[i].state && publicPid[i]==n)break;
        if(!q||i==*k->capacity)return 1;
        taskQuantum[i]=q;field("Quantum ",q);puts80(" /1024 s");
        return 0;
    }
    if(EQ(name,"nice")){
        if(argc>2&&EQ(argv[1],"-n")){n=atoi(argv[2]);i=3;}
        else if(argc>1&&argv[1][0]=='-'){n=atoi(argv[1]+1);i=2;}
        q=quantum(n);if(!q)return 2;
    }
    if(i>=argc||os->busy()){
        puts80(os->busy()?"job active":"usage: time command [args]");
        return 2;
    }
    if(EQ(name,"time")){
        char *base=strrchr(argv[i],'/');
        char *p=base?base+1:argv[i];
        for(;*p;p++)if(*p>='A'&&*p<='Z')*p+=32;
        base=base?base+1:argv[i];
        if(EQ(base,"time")||EQ(base,"benchmark")||EQ(base,"nice"))return 2;
    }
    *REQUEST=0;
    for(;i<argc;i++){
        if(strlen(REQUEST)+strlen(argv[i])>=150)return 2;
        if(*REQUEST)strcat(REQUEST," ");
        strcat(REQUEST,argv[i]);
    }
    init();
    /* Utiliser la même horloge pour real, user et sys. */
    if(RTC->active&&EQ(name,"time"))saved->source=2;
    begin();RTC->nextQuantum=q;
    if(EQ(name,"time")){
        timed->start=saved->start;timed->source=saved->source;
        timed->user=RTC->snapUser;timed->sys=RTC->snapSys;
        m->refresh=5;
    }else m->refresh=3;
    return 0;
}
/* Echantillon borne, sans masquer les IRQ. Le cout par retour court
 * est estime a partir des cycles mesures par le banc Apple2js. */
static int irqbench(void){
    u32 start,delta,count;
    u16 i,cost;
    if(!RTC->active){puts80("No periodic IRQ");return 1;}
    k->sample();start=RTC->snapSys;count=RAW_IRQ;
    for(i=0;i<60000;i++){
        k->sample();
        if(RTC->snapSys-start>=1024)break;
    }
    delta=RTC->snapSys-start;
    count=RAW_IRQ-count;
    outs(EVENT_NAME);field(" Hz ",EVENT_RATE);field(" IRQ ",count);
    field(" elapsed ms ",milliseconds(delta));putchar(10);
    if(delta<1024){puts80("IRQ timeout");return 1;}
    /* Moyennes arrondies du banc 0.11.11, sans attente du 68705. */
    cost=EVENT_KIND==4?311:EVENT_KIND==2?117:EVENT_KIND==3?123:116;
    field("Estimated short IRQ cycles/s ",(u32)cost*EVENT_RATE);putchar(10);
    return 0;
}
int program(int argc,char **argv){
    char *name=strrchr(argv[0],'/');
    name=name?name+1:argv[0];k=os->monitor;m=k->m;
    if(!EQ(name,"benchmark"))return wrapper(name,argc,argv);
    if(argc==2&&EQ(argv[1],"-i"))return irqbench();
    if(m->refresh!=2){
        if(argc>2||(argc==2&&!EQ(argv[1],"-r"))){puts80("usage: benchmark [-r|-i]");return 2;}
        if(os->busy()){puts80("job active");return 1;}
        init();saved->stage=0;
        if(!local(argc==2)){puts80("benchmark failed");return 1;}
    }else{
        if(saved->stage==1){
            if(m->forks==saved->forks)return 1;
            finish("fork");
        }else if(saved->stage==2){
            if(m->launches-saved->loads<2)return 1;
            finish("exec");
        }else{
            if(m->dispatches==saved->dispatch)return 1;
            finish("pipe 2K");puts80("Benchmark complete");return 0;
        }
    }
    saved->stage++;
    strcpy(REQUEST,saved->stage==1?"/usr/bin/fork":saved->stage==2?"/usr/bin/spawn":"/usr/bin/produce /bin/wc");
    begin();m->refresh=saved->stage==3?4:3;return 0;
}
