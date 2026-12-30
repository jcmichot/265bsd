#ifndef MONITOR_H
#define MONITOR_H
/* ABI de consultation 0.9.4. Lecture synchrone depuis une commande appel.
 * Toutes les adresses pointent hors de la fenêtre des commandes. */
typedef struct {
    u8 state,parent,status,retry,fd[8],pending;
    u16 handler[4],turns;
    char name[12];
    u16 bytes,irq;
} Process;
typedef struct {
    u32 reads,writes,errors,auxReads,auxWrites,netRx,netTx;
    u32 launches,exits,forks,signals,dispatches,x80;
    u16 transfers[64];
    /* Dirty bits only, no in-memory message history. */
    u8 logFlags,lastSignal,lastExit;
    u8 refresh,view,offset,delay,remaining;
} Metrics;
typedef struct {
    u16 version;
    u8 timer;
    u8 *capacity;
    Metrics *m;
    Process *tasks;
    u8 *pages,*mapped,*bankmap,*slot,*ip,*clock,*serial,*tty;
    u16 *tags;
    u8 *super,*reserved,*bg;
    u32 *irqTotal;
    u8 (*regread)(u16);
    u8 (*serialKey)(void);
    u16 residentEnd,lcEnd;
    void (*sample)(void);
    u8 *native;
} Monitor;
extern Metrics counters;
extern Process tasks[];
extern u8 pages[],mapped[],slot,ip[],bankmap[],super[],reserved;
extern u16 tags[];
extern u32 irqTotal;
extern u8 rd(u16);

#endif
