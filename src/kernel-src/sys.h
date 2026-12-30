#ifndef BSD65_H
#define BSD65_H
#include "msg.h"
#include <string.h>
typedef unsigned char u8;
typedef unsigned int u16;
typedef unsigned long u32;
#include "clock.h"
#include "aout.h"
u8 executable(u16,Exec*);
void mounts(char *arg);
extern u8 second,mountedPro,csSlot;
extern u8 mac[];
extern char mountPath[];
#define REG(a) (*(volatile u8 *)(a))
void __fastcall__ emit(u8 c);
void text(const char *s);
void number(u16 value);
void flush(void);
u8 key(void);
void nfscmd(char *,char *);
void ipcmd(char *cmd,char *arg);
void transfercmd(char *cmd,char *arg);
void netcmd(char *cmd, char *args);
void detect(void);
void netinfo(void);
extern u8 serialSlot,clockSlot,serial;
extern u16 pos,swapStart,output;
extern u32 writepos;
extern char line[];
extern u8 failed;
extern u8 streaming;
extern u8 fsStage,noCache,background,driveError,readOnly;
extern u16 errorBlock;
u8 groupPresent(void);
u8 io(u8 op,u16 block,void *ptr);
void console(char *arg);
void cards(void);
void showCards(void);
void __fastcall__ serput(u8 c);
u8 serget(void);
void execute(void);
u16 findCommand(char *name);
void sh(char *s);
u8 editSave(char *name,void *data,u16 length);
u8 linkfile(char *src,char *dst);
u8 markexec(u16 ino);
u8 overlay(u8 id);
#define OVL_COUNT 9
/* 39-byte V7 task records. Eleven characters and a trailing NUL. */
#define TASKS 64
typedef struct { u16 uid,gid; char name[12],home[20]; u16 extra[4]; } Identity;
extern Identity identities[9];
extern u8 suDepth;
#define CURRENT identities[suDepth]
/* Only BRK services temporarily select a task credential. */
typedef struct { u16 uid,gid,ruid,rgid; } Owner;
extern Owner *caller;
#define EUID (caller?caller->uid:CURRENT.uid)
#define EGID (caller?caller->gid:CURRENT.gid)
extern u8 maxproc,paging;
u8 pageTarget(char*);
/* Page 2 is private to BSD65 below the Lua registers at $2f0. */
#define wakeAt ((u16*)0x200)
#define alarmFn ((u16*)0x6f80)
/* Tables par emplacement, indépendantes du PID visible. */
#define taskHigh ((u16*)0x7000)
#define taskAlarm ((u16*)0x7080)
#define taskQuantum ((u8*)RTC->slice)
#define publicPid ((u8*)RTC->taskPid)
/* Free part of page 2. Device number 1 is the root disk. */
#define devDir (*(u16*)0x2b0)
#define diskBlocks ((u16*)0x2b2)
#define isDisk(i) ((i)>=32771u && (i)<=32793u)
/* 14 unités, deux par slot. Sélecteurs $40..$4d réservés au Disk II. */
/* Page 2, apres les positions des 14 lecteurs. */
#define romTest REG(0x2d6)
#define serialROM REG(0x2d7)
#define clockROM REG(0x2d8)
#define diskROM REG(0x2d9)
#define wizTest REG(0x2da)
#define csTest REG(0x2db)
/* time doit survivre aux programmes qui reutilisent $7100..$75ff. */
typedef struct {u32 start,user,sys,end;u8 source;} TimeRun;
#define timed ((volatile TimeRun*)0x2dc)
#define fdMask REG(0x2c6)
#define proDrive REG(0x2c7)
/* Fixed LC directory. Four parallel arrays keep 6502 indexing cheap. */
#define MROOT ((u16*)0xe070)
#define MEND ((u16*)0xe090)
#define MBASE ((u16*)0xe0b0)
#define MKIND ((u8*)0xe0d0)
#define MDRIVE ((u8*)0xe0e0)
#define MSLOT REG(0xe0f0)
#define MREPLAY REG(0xe0f1)
#define MCOUNT 16
#define MSERIAL(i) (((i)>>10)&15)
#define LOCALINO(i) ((i)>=16384?((i)&1023):(i))
#define CHILDINO(i,n) ((i)>=16384?((n)<1024?(((i)&0xfc00)|(n)):0):(n))
#define fdFirst 32780u
#define fdSelect(ino) ((u8)((ino)-fdFirst+64))
#define rtcKind REG(0x2a1) /* 1 PIA, 2 uPD1990, 3 DS1216 */
#define rtcPort REG(0x2a2)
#define lastPid REG(0x2a0)
#define signalTargets ((u8*)0x7100)
#define INDEXSPAN 336u
#define INDEXSTART (191u+16u*INDEXSPAN)
#define VIDEO_BLOCKS 96u /* pages $0200..$bfff plus one spare block */
#define EXEC_BACKUP 14u
#define EXTRA_BLOCKS (EXEC_BACKUP+276u+2u+16u*INDEXSPAN+2u*VIDEO_BLOCKS)
#define XBLOCKS 2048u /* dedicated extended heap backing store */
#define SWAPBLOCKS 256 /* seuls les PID sans banque utilisent le disque */
extern u8 swapLimit,contextBanks,leases[5],bankCount,bankmap[];
extern u16 diskSwaps,ramSwaps,hits,misses;
void auxblock(u8 op,u8 bank,u8 page,void *ptr);
void schedule(char *name,u8 pipeline);
#define OVL_SIZE 21
#define BAD 65535u
#define DIR 0x4000
#define REGULAR 0x8000u
/* L'interface VFS ne publie aucun champ d'inode PDP-11. */
typedef struct {
    u8 (*mount)(void);
    u16 (*find)(const char *);
    u16 (*create)(const char *,u8);
    u8 (*unlink)(const char *,u8);
    u32 (*size)(u16);
    u16 (*mode)(u16);
    u16 (*read)(u16,u32,void *,u16);
    u16 (*write)(u16,u32,void *,u16);
    u8 (*truncate)(u16);
    void (*list)(u16);
} Filesystem;
extern const Filesystem *fs;
extern u16 cwd;
extern char pathbuf[];
u8 chdir65(const char *name);
u16 storefile(char *name,void *data,u16 length,u8 append);
#endif

/* Les quatre premiers contextes disposent de 64 blocs de swap.
 * Deux tubes alternent ensuite sur 95 blocs chacun. Conserver en RAM
 * les 256 premiers octets et une page de 512 octets par tube. */
#define PIPE_MAX 48896u
#define PIPE_PAGE(pos) (((pos)-256u)>>9)
#define PIPE_INDEX(pos) (256u+(((pos)-256u)&511u))
u8 pipeBlock(u8 op,u8 *buf,u16 pos);
