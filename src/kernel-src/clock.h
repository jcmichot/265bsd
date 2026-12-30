#ifndef BSD_CLOCK
#define BSD_CLOCK
/* Page 3 apres les cinq vecteurs historiques. Les compteurs de temps
 * sont exprimes en unites de temps a 1024 Hz. */
typedef struct {
    u8 active,idle;
    u32 system,idleTicks,boot;
    u8 slice[64];
    u32 load[3],last;
    u32 snapUser,snapSys,snapIdle;
    u8 taskPid[64];
    u32 started; /* Epoch initiale conservee en mode calendrier seul. */
    /* Les superviseurs partagent la pile noyau. 0 absent, 1 actif, 2 en attente. */
    u8 systemState[8],systemParent[7],consolePid,adopted,consoleStarts;
    u16 passes;
    u8 lastJob;
    u32 adjustment; /* UTC offset for the physical calendar, modulo 2^32. */
    char leaseClient[7]; /* Name of the cooperative DHCP overlay. */
    u8 nextQuantum,bridge,readWall;
    u32 wall; /* Dernière relecture explicite par date et uptime. */
} Clock;
#define RTC ((volatile Clock*)0x310)
void clockInit(void);
void sampleClock(void);
void stamp(u8 *);
u8 timedCall(void);
u8 expired(u8);
#endif
#ifndef EVENT_KIND
/* Page 2 entre time, la boîte Lua et le port disque. */
#define EVENT_KIND REG(0x2ed)
#define EVENT_STEP REG(0x2ee)
#define VIA_SLOT REG(0x2ef)
#define VIA_TEST REG(0x2f5)
#define VIA_FIRST REG(0x2f6)
#define VIA_PAIR REG(0x2f7)
/* A verified pair without a base VIA uses native Phasor decoding. */
#define PHASOR_MASK (VIA_PAIR & ~VIA_FIRST)
#define IRQ_TEST REG(0x2f8)
#define IRQ_PASS REG(0x2f9)
#define IRQ_OTHER REG(0x2fa)
#define MOUSE_SLOT REG(0x2fb)
#define MOUSE_RATE REG(0x2fc)
#define PREFERRED REG(0x2fd)
#define RAW_IRQ (*(volatile u32*)0x3ea)
#define EVENT_SLOT (EVENT_KIND==4?MOUSE_SLOT:VIA_SLOT?VIA_SLOT:*k->clock)
#define EVENT_NAME (EVENT_KIND==4?"AppleMouse II":EVENT_KIND==2?((u8)(PHASOR_MASK & (1u<<VIA_SLOT))?"Phasor native":"Mockingboard/Phasor"):EVENT_KIND==3?"ThunderClock":"TimeMaster")
#define EVENT_RATE (EVENT_KIND==4?MOUSE_RATE:EVENT_KIND==2?128:EVENT_KIND==3?64:1024)
#endif
