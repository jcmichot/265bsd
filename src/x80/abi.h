#ifndef BSD65_CALL_ABI
#define BSD65_CALL_ABI
#ifdef BSD65_SOURCE_TREE
#include "../kernel-src/sys.h"
#include "../kernel-src/monitor.h"
#else
#include "../sys.h"
#include "../monitor.h"
#endif
#include "../bash/frame.h"
/* ABI appel, commandes de premier plan. La table reste en RAM principale.
 * Tous les participants emploient la même pile C cc65 en page zéro $80. */
typedef struct {
    const Filesystem **volume;
    void (__fastcall__ *put)(u8);
    void (*print)(const char *);
    u8 (*getinode)(u16,u8*,u8);
    u16 (*save)(char*,void*,u16,u8);
    u8 (*chmodx)(u16);
    char *command;
    char *arguments;
    u8 **input;
    u16 *length;
    u16 *destination;
    u8 *drive;
    u8 **capture;
    /* Extension 0.8.1, les anciens offsets sont conservés. */
    u8 (*block)(u8,u16,void *);
    u8 (*link)(char*,char*);
    u8 (*busy)(void);
    char *cwdName;
    u16 *swapBase,*lastBlock,*irq,*runs,*contexts,*relocs;
    u16 *ramCount,*diskCount,*hitCount,*missCount;
    u8 *banks,*stage,*error,*locked,*uncached;
    void (*scanCards)(void);
    u16 *secondEnd;
    void (__fastcall__ *plot)(u8);
    u8 *loan;
    u16 *cursor;
    void (*refresh)(void);
    u8 (*getkey)(void);
    void (*aux)(u8,u8,u8,void*);
    u8 (*replace)(char*,void*,u16);
    void (*decimal)(u16);
    BashFrame *shell;
    const Monitor *monitor;
    u8 *lastStatus,*proMounted,*nfsMounted;
    char *point;
    u16 *cwd;
    u8 *cs,*ip4,*ether;
    u16 *mountIno;
    void (*yieldCPU)(void);
    /* The pool limit is fixed before the first temporary file is opened. */
    u16 *poolSize,*poolUsed;
    char *bindings;
    u8 *attributes;
    u8 *groups;
    char *consoleLine; /* Resident 160-byte console handoff, outside X80. */
    u8 *suDepth;
    Identity *ids;
} Xapi;
typedef u8 (*Xentry)(Xapi*);
#endif
