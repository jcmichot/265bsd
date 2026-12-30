/* TIMER=2: TimeMaster, ThunderClock and DS1216 in priority order. */
#include "sys.h"
#include "monitor.h"
#pragma code-name ("CLOCK")
extern void latch(void);
extern void enableClock(void);
extern u8 pid;
#define DATA ((u8*)0x9f80)
#define CALL REG(0x9f02)
#define ARG REG(0x9f04)
#define PA REG(0xc000u+rtcPort)
#define PB REG(0xc002u+rtcPort)
#define CRA REG(0xc001u+rtcPort)
#define CRB REG(0xc003u+rtcPort)

extern void readSerialClock(void);
#define digits ((u8*)0x2a4)
static u32 total(void){
    return RTC->snapUser+RTC->snapSys+RTC->snapIdle;
}
#if TIMER==2
/* La carte donne la date civile. Le pont, quand il est présent,
 * donne séparément les secondes simulées depuis l'amorçage. */
#define SIM (*(volatile u32*)0x2f0)
static u8 simulated(void){
    if(*(u16*)0x8a0!=0x5342||*(u16*)0x8a2!=0x3644)return 0;
    REG(0x42)=5;REG(0x43)=0x70;
    REG(0x2fe)=255;REG(0x2ff)=0xb6;
    return !REG(0x2fe);
}
static u8 pair(u8 reg,u8 mask){
    u8 hi,lo;
    PB=reg;hi=PA&mask;
    PB=reg-1;lo=PA&15;
    if(lo>9||hi>9)return 255;
    return hi*10+lo;
}
static u32 calendar(void){
    static const u8 lengths[]={31,28,31,30,31,30,31,31,30,31,30,31};
    u16 y,i;
    u32 days;
    u8 mo,d,h,m,s,n;
    days=0;
    if(rtcKind!=1){
        readSerialClock();
        s=digits[1];m=digits[2];h=digits[3];d=digits[5];mo=digits[6];y=digits[7];
    }else{
    PB=16; /* HOLD pendant la lecture de tous les chiffres. */
    /* Lire les secondes avant le premier accès aux dizaines d'année. */
    s=pair(49,15);y=pair(60,15);mo=pair(58,15);d=pair(56,3);
    h=pair(53,3);m=pair(51,15);PB=47;
    /* Si le chiffre des dizaines saute alors que les unités sont
     * identiques, la décennie de référence évite un bond de 10 ans. */
    if(RTC->bridge && y<=99 && y%10==REG(0x2f4)%10)y=REG(0x2f4);
    }
    if(y>99||mo<1||mo>12||!d||h>23||m>59||s>59)return 0;
    y+=y<70?2000:1900;
    for(i=1970;i<y;i++)days+=365+!(i&3);
    for(i=1;i<=mo;i++){
        n=lengths[i-1]+(i==2&&!(y&3));
        if(i<mo)days+=n;
        else if(d>n)return 0;
    }
    return (days+d-1)*86400UL+(u32)h*3600+60u*m+s;
}
#endif
#pragma code-name ("INIT")
#if TIMER==2
/* Le verrou bas de T1 est lisible sans acquitter le compteur actif.
 * Ne jamais toucher au PSG ni au sens des ports des VIA. */
static u8 via(volatile u8 *v){
    u8 old,seen;
    if(v[14]!=0x80 || (v[13]&128))return 0;
    old=v[6];
    v[6]=old^0x5a;
    seen=v[6];
    v[6]=old;
    return seen==(old^0x5a) && v[6]==old;
}
static void probeTimers(void){
    u8 i,bit;
    volatile u8 *v,*second;
    MOUSE_SLOT=0;
    VIA_TEST=VIA_FIRST=VIA_PAIR=VIA_SLOT=0;
    for(i=1;i<=7;i++){
        bit=1u<<i;
        if(i==REG(0xe06f) || !(romTest&bit) || ((clockROM|serialROM|diskROM)&bit))continue;
        if(i==3 && !(REG(0xc017)&128))continue;
        v=(volatile u8*)(0xc000u+256*i);
        second=v+128;
        /* Signature AppleMouse et table de fonctions de la ROM. */
        if(v[5]==0x38 && v[7]==0x18 && v[11]==1 && v[12]==0x20 &&
           v[0xfb]==0xd6 && v[0xff]==1){
            if(!MOUSE_SLOT)MOUSE_SLOT=i;
            continue;
        }
        VIA_TEST|=bit;
        /* Native Phasor selects VIA 1 at +$10 and VIA 2 at +$80.
         * Never touch the mode switches in the slot I/O window. */
        if(via(v))VIA_FIRST|=bit;
        else {
            if(v[14]==0x80 || !via(v+16))continue;
            v+=16;
        }
        if(!via(second))continue;
        /* Deux verrous indépendants, pas une seule VIA en miroir. */
        {
            u8 save=v[6],other=second[6];
            v[6]=other^255;
            if(second[6]==other)VIA_PAIR|=bit;
            v[6]=save;
        }
    }
}
#endif
void initBody(void){
    memset((void*)RTC,0,sizeof(Clock));
#if TIMER==2
    RTC->bridge=simulated();
    /* The uPD1990A carries no year. Use the build year off bridge. */
    if(!RTC->bridge)REG(0x2f4)=26;
    if(clockSlot){
        rtcPort=0x80+16*clockSlot;
        CRA=0;CRB=0;PA=0;PB=255;CRA=4;CRB=4;
        rtcKind=((CRA&63)==4 && (CRB&63)==4)?1:2;

    }else rtcKind=3;
    RTC->boot=RTC->started=calendar();
    if(!RTC->boot && clockSlot){
        /* An unreadable card must not hide a functioning DS1216. */
        rtcKind=3;
        RTC->boot=RTC->started=calendar();
    }
    if(!RTC->boot)rtcKind=0;
    probeTimers();
    enableClock();
#endif
}
#pragma code-name ("CLOCK")
/* Moyenne exponentielle du nombre de taches pretes. Unites 1/65536.
 * Evaluer au retour dans le noyau sans calcul long dans l'IRQ. */
void sampleBody(void){
    static const u16 period[]={60,300,900};
    u32 t,target=0,value;
    u8 i;
#if TIMER==2
    if(RTC->readWall){
        RTC->readWall=0;
        if(RTC->active)RTC->bridge=simulated();
        RTC->wall=rtcKind&&RTC->active?calendar():0;
    }
    /* Une carte sans cavalier IRQ conserve sa fonction calendrier. */
    if(!RTC->active&&RTC->started){
        /* La RTC est civile. Ne jamais soustraire une date invalide ni
         * faire reculer le temps ecoule lors d'une remise a l'heure. */
        RTC->bridge=simulated();
        t=calendar();
        if(t)RTC->boot=t+RTC->adjustment;
        if(RTC->bridge)t=SIM;
        else{
            if(t<RTC->started)return;
            t-=RTC->started;
            if(t-RTC->last>31622400UL)return;
        }
        if(t<=RTC->last)return;
    }else
#endif
    {
        latch();
        t=total()>>10;
    }
    /* Eviter une boucle de rattrapage interminable apres une longue pause. */
    if(t>RTC->last+900UL)RTC->last=t-900UL;
    if(t<RTC->last){
        /* Un tour du compteur de 1024 Hz represente 2^22 secondes. */
        RTC->boot+=4194304UL;
        RTC->last=0;
    }
    if(t==RTC->last)return;
    for(i=0;i<maxproc;i++)
        if(tasks[i].state==1&&!tasks[i].retry)target+=65536UL;
    while(RTC->last<t){
        for(i=0;i<3;i++){
            value=RTC->load[i];
            if(target>value)value+=(target-value)/period[i];
            else value-=(value-target)/period[i];
            RTC->load[i]=value;
        }
        RTC->last++;
    }
}
static u32 now(void){
    if(!RTC->active){sampleBody();return RTC->boot;}
    latch();
    return RTC->boot+(total()>>10);
}
/* V7 PDP-11, mot fort en premier. Conserver atime en lecture. */
void stampBody(u8 *p){
    u32 t;
    if(!RTC->boot||!*(u16*)p)return;
    t=now();
    if(!*(u32*)(p+52)){
        *(u16*)(p+52)=t>>16;*(u16*)(p+54)=t;
    }
    *(u16*)(p+56)=*(u16*)(p+60)=t>>16;
    *(u16*)(p+58)=*(u16*)(p+62)=t;
}
/* BRK 13/116 retournent deux entiers 32 bits dans la fenetre syscall.
 * Les delais sont bornes pour comparer les unites de 1/128 s modulo 65536. */
u8 timedBody(void){
    u16 t,old;
    if(!RTC->active){
        if(!RTC->boot||(CALL!=13&&CALL!=116))return 255;
        *(u32*)DATA=now();*(u32*)(DATA+4)=0;return 0;
    }
    latch();t=total()>>3;
    if(CALL==13||CALL==116){
        if(!RTC->boot)return 255;
        *(u32*)DATA=RTC->boot+(total()>>10);
        *(u32*)(DATA+4)=((total()&1023)*1000000UL)>>10;
        return 0;
    }
    if(CALL==27){
        old=taskAlarm[pid];
        taskAlarm[pid]=ARG?(t+128u*ARG+1):0;
        if(ARG&&!taskAlarm[pid])taskAlarm[pid]=1;
        return old&&(int)(old-t)>0?(old-t+127u)>>7:0;
    }
    if(!wakeAt[pid]&&ARG){
        wakeAt[pid]=t+128u*ARG+1;
        if(!wakeAt[pid])wakeAt[pid]=1;
    }
    if(wakeAt[pid]&&(int)(wakeAt[pid]-t)>0)return 254;
    wakeAt[pid]=0;return 0;
}
u8 expiredBody(u8 i){
    u16 end=taskAlarm[i];
    if(!end)return 0;
    latch();
    if((int)(end-(u16)(total()>>3))>0)return 0;
    taskAlarm[i]=0;return 1;
}
