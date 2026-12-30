#include "sys.h"
#include "monitor.h"
typedef char ProcessStrideCheck[1/(sizeof(Process)==39)];
extern u8 accessLocal(u16 ino,u8 bit);
extern u16 modeNode(u16);
#include <stdlib.h>
extern void run(void);
extern u8 __fastcall__ standalone(u8 pipeline);
extern u8 __fastcall__ keepGuest(u8 mustPark);
#pragma code-name ("PROC")
#pragma rodata-name ("RODATA")
#define IMAGE ((u8*)0x8000)
#define RESUME REG(0x9f00)
#pragma bss-name ("TASKDATA")



u8 pid;
#pragma bss-name(push,"SHELLSTATE")
static Owner owners[TASKS];
Owner *caller;
#pragma bss-name(pop)
u8 background;
u8 front; /* indice + 1 de la commande ajoutée au premier plan */

#define queue ((u8*)0x280)
static u8 head,tail;
#pragma code-name ("CODE")
u8 getbyte(void) {
    if(head==tail) return 0;
    return queue[head++ & 31];
}
void __fastcall__ channel(u8 c) {
    if((u8)(tail-head)<32) queue[tail++ & 31]=c;
}
/* Un emplacement de 16 blocs par tâche. Le dernier contient la pile
 * et le contexte, même pour les programmes les plus courts. */

u8 pages[TASKS],mapped[TASKS];

u8 runBank;
u16 bankRuns,contextBlocks,relocated;

/* Bit 7 records ownership of extended allocations until exec or slot reuse. */
u8 native[TASKS];
static u8 direct,inherit;
extern u8 memoryGate(void);
/* Avec une seule banque, le deuxième processus BRK peut emprunter
 * les 8 Kio d'annulation. editor() les libère avant toute édition. */
u8 borrowed;
#pragma code-name ("PROC")
/* See swap65.inc for the per-transfer plan and context layout. */
extern u8 swap(u8 op,u8 task);
static u16 inputPos;
extern u8 *pipein;
extern u16 pipeLen;
#pragma code-name ("CODE")
/* Déplacer une image relogeable sur la seconde page lorsque de la RAM
 * additionnelle est disponible. La table est exclue de la BSS. */
u16 relocate(u16);
#pragma code-name ("CLOCK")
u16 relocBody(u16 len) {
    u16 size,pos,off;
    if(len<10||len>5120)return 0;
    len-=2;
    size=*(u16*)(IMAGE+len);
    if(size<6||size>len||((len-size)&1))return 0;
    for(pos=size;pos<len;pos+=2){
        off=*(u16*)(IMAGE+pos);
        if(off>=size)return 0;
        if(bankCount>1)IMAGE[off]++;
    }
    if(bankCount>1){
        memmove(IMAGE+256,IMAGE,size);
        size+=256;
        relocated++;
    }
    return size;
}
#pragma code-name ("PROC")
static u8 reason;

u8 groups[TASKS];
static u16 fifoNodes[4];
static u8 focus,ttyGroup;
u16 stdinNode,fifoOut;
static u8 redirectTask,seenWriter[4];

extern u8 __fastcall__ extraCall(u8 op);
#define ENV_BASE ((char*)0x9b00)
#define EXEC_ARGS ((char*)0x9d00)
#define CEILING REG(0x9def)

/* The bank payload is not a relocation stream. Both launch and execve
 * must validate it before modifying the caller's image or environment. */
#pragma code-name ("CLOCK")
u8 __fastcall__ bankHeaderBody(Exec *h){
    return h->flags==(A_MULTI|A_PROC) && h->codeSize==4096 &&
           !h->data && h->syms<128 && h->bss==512 &&
           (h->syms || h->reloc) && !(h->reloc & 2047);
}
#pragma code-name ("PROC")
extern u8 __fastcall__ bankHeader(Exec *h);
/* The last guest may be an orphan. Drop the lease on exit or exec,
 * never when the first child merely replaces its image. */
extern void __fastcall__ releaseGuest(u8 id);
extern u16 nodeRead(u16,u32,void *,u16);
/* The service overlay cannot use the scheduler's overwritten globals. */
#define RINO (*(u16*)0x71e0)
#define RSIZE (*(u16*)0x71e2)
/* Set-ID applies only to the scheduled local image. Capture credentials
 * after validation. A normal exec preserves both effective IDs. */
#pragma code-name(push,"CODE")
static void installOwner(u8 slot,u16 ino,u8 replacing){
    extern u8 *inodeAddress(u16);
    Owner *o=owners+slot;
    u16 *p;
    if(!replacing){
        o->uid=o->ruid=CURRENT.uid;
        o->gid=o->rgid=CURRENT.gid;
    }
    if(!ino||ino>8192)return;
    p=(u16*)inodeAddress(ino);
    if(!p)return;
    if(*p&04000)o->uid=p[2];
    if(*p&02000)o->gid=p[3];
}
#pragma code-name(pop)
static u8 load(char *name,u8 task,u8 replacing) {
    Exec h;
    char *arg=strchr(name,' ');
    u16 ino,len;
    if(arg)*arg++=0;
    /* A committed execve image has already passed lookup and
     * validation. Reopening its path here would break atomicity. */
    if(replacing==2 && RSIZE){ino=RINO;goto prepared;}
    ino=findCommand(name);
    reason=ino?BADEXEC:NOTFOUND;
    if(!ino || !((len=fs->mode(ino))&0111)||(len&DIR)) return 0;
    if(!executable(ino,&h))return 0;
    if(h.flags&A_AUTO){
        RINO=ino;
        if(extraCall(92))return 0;
prepared:
        len=RSIZE;
        h.flags=A_PROC;
        h.bss=512; /* Keep argv and envp in the MP1-compatible window. */
        goto installed;
    }
    if(len&01000)return 0;
    if(bankHeader(&h)){
        h.entry=0; /* Normalized header marks a scheduled bank image. */
        h.flags=A_PROC;
        h.reloc=0;
    }else{
        if(h.flags>3||h.syms||h.flags==2)return 0;
        if(fs->size(ino)>7696||(u32)h.codeSize+h.data+h.bss>7680){reason=TOOBIG;return 0;}
    }
    len=h.codeSize+h.data+h.reloc;
    if(h.bss==512 && h.flags==A_PROC){
        if(replacing==1 && CEILING!=0x9b)return 0;
        if(len>6912)return 0;
        if(!replacing && extraCall(0))return 0;
    }
    pages[task]=(len+511)/512;
    if(nodeRead(ino,16,IMAGE,len)!=len)return 0;
    if(!h.entry)
        *(u16*)(IMAGE+6)=ino;
installed:
    installOwner(task,ino,replacing);
    {char *base=strrchr(name,47);if(base)name=base+1;}
    strncpy(tasks[task].name,name,11);tasks[task].name[11]=0;
    tasks[task].bytes=len;
    counters.launches++;
    mapped[task]=0;
    if(bankCount==1 && (native[task]&72)==72 && taskQuantum[task]==240)taskQuantum[task]=0;
    releaseGuest(task);
    native[task]=h.flags&A_PROC;
    if(h.flags&A_RELOC){
        /* Mapping and relocation are independent. Fixed BRK images
         * certified for AUX have no relocation trailer. */
        if(h.reloc)len=relocate(len);
        if(!len)return 0;
        native[task]=1;
#if TIMER!=1
        if(!RTC->active&&!direct&&swapLimit>task+1)mapped[task]=bankmap[1+task];
#endif
    }
    if(native[task]&&len>7424)return 0;
    if(h.bss==512 && h.flags==A_PROC){
        memset(IMAGE+len,0,6912-len);
        if(replacing!=2)memset(EXEC_ARGS,0,160);
        memset((void*)0x9dee,0,530);
        CEILING=0x9b;
    }else{
        if(replacing==2 && len<=7424){
            memset(IMAGE+len,0,7424-len);
            memset((void*)0x9da0,0,608);
        }else memset(IMAGE+len,0,8192-len);
        CEILING=0x9d;
    }
    if(native[task]){
        pages[task]=15;
        if(arg)strcpy((char*)0x9d00,arg);
        if(mapped[task]){
            u8 k;
            for(k=0;k<15;k++)
                auxblock(2,mapped[task],0x80+2*k,IMAGE+512u*k);
        }
    }
    /* La première image est déjà en place, il suffit de la lancer. */
    if(direct&&(native[task]||direct==2))return 1;
    direct=0;
    return swap(2,task);
}
/* Le numéro zéro désigne un descripteur libre. fork et dup partagent
 * les positions et gardent les extrémités du tube ouvertes. */
#define NF 8
#define OPEN 32
#define PIPES 4
#define ERROR 255
#define BLOCKED 254
#define READY 1
#define ZOMBIE 2
#define STOP 3
#define CALL REG(0x9f02)
#define RESULT REG(0x9f03)
#define ARG REG(0x9f04)
#define COUNT REG(0x9f05)
#define PATH ((char*)0x9f10)
#define DATA ((u8*)0x9f80)
#define INPUT 1
#define OUTPUT 2
#define READER 3
#define WRITER 4
#define FILEIN 5
#define FILEOUT 6
typedef struct {
    u8 type,refs;
    u16 node;
    u32 pos;
} Handle;
typedef struct {
    u8 data[128],in,out,readers,writers;
} Ring;
#pragma bss-name(push,"TASKSLOT")
Process tasks[TASKS];
#pragma bss-name(pop)

static Handle table[OPEN];

static Ring rings[PIPES];
#define SELF tasks[pid]

u8 attach(u8,u8,u16);
void detach(u8,u8);
#pragma code-name ("PROCEX")
#pragma code-name ("CODE")
static u8 handle(u8 type){
    u8 h;
    if(type<=OUTPUT)return type;
    for(h=3;h<OPEN&&table[h].refs;h++);
    return h;
}
#pragma code-name ("CLOCK")
u8 attachBody(u8 t,u8 type,u16 node) {
    u8 d,h;
    for(d=0;d<NF&&tasks[t].fd[d];d++);
    /* Les descriptions de console sont partagées entre jobs. */
    h=handle(type);
    if(d==NF||h==OPEN)return ERROR;
    tasks[t].fd[d]=h;
    table[h].refs=1;
    table[h].node=node;
    table[h].pos=0;
    table[h].type=type;
    return d;
}
void detachBody(u8 t,u8 d) {
    Handle *f=&table[tasks[t].fd[d]];
    tasks[t].fd[d]=0;
    if(f->type<=OUTPUT||--f->refs)return;
    if(f->type==READER)rings[f->node].readers--;
    if(f->type==WRITER)rings[f->node].writers--;
}
#pragma code-name ("PROC")
extern u8 duplicate(void);
#pragma code-name ("CLOCK")
u8 duplicateBody(void){
    u8 i=COUNT;
    Handle *f=&table[SELF.fd[ARG]];
    if(CALL==41)for(i=0;i<NF&&SELF.fd[i];i++);
    if(i>=NF)return ERROR;
    if(i!=ARG){
        if(SELF.fd[i])detachBody(pid,i);
        SELF.fd[i]=SELF.fd[ARG];
        if(f->type>OUTPUT)f->refs++;
    }
    return i;
}
#pragma code-name ("PROC")
extern void clearVideo(void);
static void finish(u8 t,u8 status) {
    u8 k;
    /* Restore the foreground screen while the MP1 lease is still
     * identifiable. Leave ordinary shell output and background jobs alone. */
    if(status==130 && (native[t]&64) && (!background || front==t+1))
        clearVideo();
    releaseGuest(t);
    taskAlarm[t]=wakeAt[t]=alarmFn[t]=0;
    for(k=0;k<NF;k++)detach(t,k);
    for(k=0;k<maxproc;k++)if(tasks[k].parent==t+1) {
        RTC->adopted++;tasks[k].parent=255; /* orphelin adopté par init */
        if(tasks[k].state==ZOMBIE)tasks[k].state=0;
    }
    tasks[t].state=(u8)(tasks[t].parent-1)<TASKS?ZOMBIE:0;
    tasks[t].status=status;counters.exits++;
    if(status){counters.lastExit=status;counters.logFlags|=8;}
}
u8 newpipe(void);
#pragma code-name ("CLOCK")
u8 pipeBody(void) {
    u8 i,r,w;
    for(i=0;i<PIPES;i++)if(!rings[i].readers&&!rings[i].writers) {
        r=attachBody(pid,READER,i);
        if(r==ERROR)return ERROR;
        w=attachBody(pid,WRITER,i);
        if(w==ERROR){detachBody(pid,r);return ERROR;}
        fifoNodes[i]=0; rings[i].in=rings[i].out=0;
        rings[i].readers=rings[i].writers=1;
        ARG=w;
        return r;
    }
    return ERROR;
}
/* Les lectures et écritures peuvent être courtes. Si rien ne progresse,
 * l'ordonnanceur réessaie sans refaire exécuter le BRK utilisateur. */
#pragma code-name ("PROC")
static u8 stream(Handle *f,u8 put) {
    u8 n=COUNT,i,used;
    Ring *r;
    if(!n)return 0;
    if(n>128)return ERROR;
    if(f->type==OUTPUT&&put) {
        /* Match the fixed-address handler installed by tools/redirect.s. */
        if(output) {
            if(failed || fs->write(output,writepos,DATA,n)!=n){
                failed=1;
                return ERROR;
            }
            writepos+=n;
            return n;
        }
        for(i=0;i<n;i++)emit(DATA[i]);
        return n;
    }
    if(f->type==INPUT&&!put) {
        if(native[pid]&&pipein&&(!front||front==pid+1)){
            if(inputPos>=pipeLen)return 0;
            if(n>pipeLen-inputPos)n=pipeLen-inputPos;
            /* Une lecture courte évite de franchir une limite de page. */
            {
                u16 off=inputPos;
                if(pipeLen>768){
                    /* Précharger la première page à côté du préfixe. */
                    if(!off&&!pipeBlock(1,pipein,256))return ERROR;
                    if(off>=768){
                        off=PIPE_INDEX(inputPos);
                        if(off==256&&!pipeBlock(1,pipein,inputPos))return ERROR;
                    }
                    if(off+n>768)n=768-off;
                }
                memcpy(DATA,pipein+off,n);
                inputPos+=n;
            }
            return n;
        }
        if((ttyGroup && groups[pid]!=ttyGroup)||(background&&front!=pid+1))return BLOCKED;
        DATA[0]=key();
        if(DATA[0]==4)return 0;
        if(DATA[0]==3){finish(pid,130);return ERROR;}
        return 1;
    }
    if(f->type==(put?FILEOUT:FILEIN)) {
        if(put)n=fs->write(f->node,f->pos,DATA,n);
        else n=fs->read(f->node,f->pos,DATA,n);
        f->pos+=n;
        if(put&&!n)return ERROR;
        return n;
    }
    if(f->type!=(put?WRITER:READER))return ERROR;
    r=&rings[f->node];
    used=r->in-r->out;
    if(put) {
        if(!r->readers)return ERROR;
        if(used==128)return BLOCKED;
        if(n>128-used)n=128-used;
        if(n==128&&!(r->in&127)){memcpy(r->data,DATA,n);r->in+=n;}
        else for(i=0;i<n;i++)r->data[r->in++&127]=DATA[i];
    } else {
        if(!used)return r->writers || (fifoNodes[f->node]&&!seenWriter[f->node])?BLOCKED:0;
        if(n>used)n=used;
        if(n==128&&!(r->out&127)){memcpy(DATA,r->data,n);r->out+=n;}
        else for(i=0;i<n;i++)DATA[i]=r->data[r->out++&127];
    }
    return n;
}
/* Conventions locales BSD. SIGKILL et SIGSTOP ne sont pas capturables. */
#pragma code-name ("CODE")
#pragma code-name ("RTCIO")
static u8 handlerIndex(u8 sig) {
    switch(sig) {
    case 14:return 4;
    case 2:return 0;
    case 15:return 1;
    case 30:return 2;
    case 31:return 3;
    }
    return ERROR;
}
#pragma code-name ("CODE")
static u16 *handler(u8 i,u8 h){
    if(h==4)return (u16*)&alarmFn[i];
    return &tasks[i].handler[h];
}
/* Internal parent links remain slot+1. Export an ID independent of
 * the swap slot. 255 is reserved for errors. Only read/write/sleep/wait can block. */
#pragma code-name ("RTCIO")
static u8 lookupPid(u8 id){
    u8 i;
    for(i=0;i<maxproc;i++)if(tasks[i].state && publicPid[i]==id)return i;
    return ERROR;
}
#pragma code-name ("CODE")
static u8 issuePid(u8 slotId){
    if(caller)owners[slotId]=*caller;
    do{
        if(++lastPid==255)lastPid=8;
    }while(lastPid==RTC->consolePid||lookupPid(lastPid)!=ERROR);
    return publicPid[slotId]=lastPid;
}
#pragma code-name ("CODE")
static u8 signalTask(u8 i,u8 sig) {
    u8 h=handlerIndex(sig);
    Process *t;
    if(i>=maxproc)return ERROR;
    t=&tasks[i];
    if(!t->state||t->state==ZOMBIE)return ERROR;
    if(sig){counters.signals++;counters.lastSignal=sig;counters.logFlags|=4;}
    if(h<5&&*handler(i,h)) {
        if(*handler(i,h)!=1){t->pending=sig;wakeAt[i]=0;}
        return 0;
    }
    switch(sig) {
    case 0:break;
    
    case 17:case 19:case 21:case 22:t->status=sig;t->state=STOP;break;
    case 18:t->state=READY;break;
    case 16:case 20:case 23:case 28:case 29:break;

    default:if(sig>31)return ERROR;finish(i,128+sig);
    }
    return 0;
}
#pragma code-name ("PROC")
/* Ces appels utilisent la fenêtre de transfert du processus. Aucun
 * pointeur vers une banque utilisateur ne survit à la commutation. */
#pragma code-name ("PROCEX")
extern u8 *sink;

extern u16 ticks;
extern void clearVideo(void);
#pragma code-name(push,"GUARD")
/* No truncation of an unterminated syscall pathname. */
static u8 validPath(void){
    u8 i;
    for(i=0;i<48;i++)if(!PATH[i])return 1;
    REG(0xe0f8)++;
    return 0;
}
#pragma code-name(pop)
static u8 consoleCall(void){
    u16 node;
    switch(ARG){
    case 0:strcpy((char*)DATA,pathbuf);return 0;
    case 1:
        if(!validPath())return ERROR;
        node=fs->find(PATH);
        if(!node)return ERROR;
        *(u32*)DATA=fs->size(node);return 0;
    case 2:
        *(u32*)DATA=RTC->last;
        return RTC->active?2:RTC->started?1:0;
    case 3:
        DATA[0]=(pipein!=0)||table[SELF.fd[0]].type==READER;
        return !(output||sink||table[SELF.fd[1]].type!=OUTPUT);
    case 5: /* Instantané des compteurs pour mem et ticks. */
        DATA[0]=bankCount;
        *(u16*)(DATA+1)=ticks;
        return 0;
    case 6:
        clearVideo();return 0;
    case 4:
        if(background&&front!=pid+1)return ERROR;
        return key();
    }
    return ERROR;
}
#pragma code-name ("PROC")
extern u8 fsSync65(void);
/* Memory faults must not return to a damaged user context. signalTask
 * applies the same exit and parent notification rules as kill(2). */
#pragma code-name(push,"CODE")
extern u8 faultReport(void);
static u8 checked(void){
    u8 result=0,sig;
    if(CALL==70)result=memoryGate();
    if(REG(0xe0f3)){
        sig=faultReport();
        REG(0xe0f3)=0;
        if(sig)return signalTask(pid,sig);
    }
    if(CALL==60)finish(pid,ARG);
    return result;
}
#pragma code-name(pop)
extern u8 termCall(void);
#pragma code-name ("PROCEX")
#pragma code-name ("PROC")
static u8 sendGroup(void){
    u8 i,d=ERROR,g=ARG?ARG:groups[pid];
    for(i=0;i<maxproc;i++)if(tasks[i].state && groups[i]==g)
        if(!signalTask(i,COUNT))d=0;
    return d;
}
#pragma code-name ("PROC")
#if GNU_AUX
extern u8 __fastcall__ forkFlags(u8 parent);
#endif
static u8 dispatchCall(void);
#pragma code-name(push,"CODE")
#pragma code-name(push,"KCONST")
/* V7 get calls return the real ID and also expose the effective ID
 * in DATA. Set calls take a 16-bit argument at ARG. */
static u8 identityCall(void){
    u16 *id=(u16*)caller;
    if(CALL>=46)++id;
    if(CALL==23||CALL==46){
        u16 wanted=*(u16*)0x9f04;
        if(wanted>32767 || (caller->uid && wanted!=id[2]))return ERROR;
        *id=id[2]=wanted;
        return 0;
    }
    *(u16*)DATA=*id;
    if(CALL==47)memcpy(DATA+2,CURRENT.extra,8);
    ARG=id[2]>>8;
    return id[2];
}
#pragma code-name(pop)
static u8 service(void){
    u8 value;
    caller=owners+pid;
    if(CALL==24||CALL==47||CALL==23||CALL==46)value=identityCall();
    else value=dispatchCall();
    caller=0;
    return value;
}
#pragma code-name(pop)
static u8 dispatchCall(void) {
    u8 i,d,pending=0;
    u16 ino;
    Handle *f;
    switch(CALL) {
    case 91:
        /* Terminal handles are reserved by allocate(). No POSIX overlay. */
        if(ARG==6){
            if(COUNT>=NF)return 0;
            return (u8)(SELF.fd[COUNT]-INPUT)<=OUTPUT-INPUT;
        }
        if(ARG==10 && bankCount==1 && (COUNT<34||readOnly))return ERROR;
        /* fall through */
    case 81:case 71:case 72:case 73:case 74:case 76:case 77:case 78:
        return extraCall(CALL);
    case 79:return sendGroup();
    case 13:case 116:case 27:case 35:return timedCall();
    case 70:case 60:return checked();
    case 36:return fsSync65();
    case 54:return termCall();
    case 65:return consoleCall();

    case 62: /* unlink, mkdir ou rmdir selon ARG. */
        if(!validPath())return ERROR;
        if(ARG==1)return !fs->create(PATH,1);
        if(ARG==0||ARG==2)return !fs->unlink(PATH,ARG==2);
        return ERROR;
    case 61:
        if(!validPath())return ERROR;
        return fs->find(PATH)||fs->create(PATH,0)?0:ERROR;
    case 0:return 0;
    case 2:
        for(i=0;i<maxproc;i++)if(!tasks[i].state) {
            pages[i]=pages[pid];
#if GNU_AUX
            native[i]=forkFlags(pid);
#else
            native[i]=native[pid]&1;
#endif
            mapped[i]=0;
            if(mapped[pid]){
                u8 k;
                for(k=0;k<15;k++)
                    auxblock(1,mapped[pid],0x80+2*k,IMAGE+512u*k);
            }
            RESULT=0;
            /* Le prochain PID peut reprendre directement l'image du
             * père après sa sauvegarde. Aucun retour utilisateur entre
             * fork et la prise en charge du fils. */
            inherit=i==pid+1;
            if(!inherit&&!swap(2,i))return ERROR;
            counters.forks++;tasks[i]=SELF;tasks[i].turns=tasks[i].irq=0;
            groups[i]=groups[pid];alarmFn[i]=alarmFn[pid];
            taskQuantum[i]=taskQuantum[pid];taskHigh[i]=0;tasks[i].parent=pid+1;
            tasks[i].retry=0;
            for(d=0;d<NF;d++)if(SELF.fd[d]>OUTPUT)table[SELF.fd[d]].refs++;
            return issuePid(i);
        }
        return ERROR;
    case 5: /* open en lecture ou création avec troncature */
        if(!validPath())return ERROR;
        if(ARG>3)return ERROR;
        ino=fs->find(PATH);
        if(ARG==3&&!ino)return ERROR;
        if(ARG==2&&ino)return ERROR;
        /* Resolve once. The existing inode is also used for permission
         * checks, so a denied read fails at open, before descriptor allocation. */
        if(ino){
            u16 mode=fs->mode(ino);
            if (mode & DIR) {
                if (ARG != 3) return ERROR;
                ARG = 0; /* Directory descriptors are always read-only. */
            } else if (ARG == 3) return ERROR;
            if(ino<=8192&&!accessLocal(ino,ARG?2:4))return ERROR;
            if((mode&0170000)==0010000)return extraCall(5);
        }
        d=attach(pid,ARG?FILEOUT:FILEIN,0);
        if(d==ERROR)return ERROR;
        if(ARG)ino=storefile(PATH,DATA,0,0);
        if(!ino){detach(pid,d);return ERROR;}
        table[SELF.fd[d]].node=ino;
        return d;
    case 63: /* waitpid, ARG=0 pour tout fils, COUNT bit 0 = WNOHANG */
        if(COUNT&2)return extraCall(63);
    case 7:
        for(i=0;i<maxproc;i++)if(tasks[i].state&&tasks[i].parent==pid+1&&
            (CALL==7||!ARG||ARG==publicPid[i])) {
            if(tasks[i].state==ZOMBIE) {
                ARG=tasks[i].status;
                tasks[i].state=0;
                return publicPid[i];
            }
            pending=1;
        }
        return pending?(CALL==63&&(COUNT&1)?0:1):ERROR;
    case 64:return maxproc;
    case 20:return publicPid[pid];
    case 66:return SELF.parent==255?1:SELF.parent?publicPid[SELF.parent-1]:RTC->consolePid;
    case 37:return signalTask(lookupPid(ARG),COUNT);
    case 48: /* signal(sig, adresse), 0 = défaut, 1 = ignorer */
        if(mapped[pid]&&*(u16*)DATA>1)return ERROR;
        i=handlerIndex(ARG);
        if(i>=5)return ERROR;
        ino=*(u16*)DATA;
        if(ino>1&&(ino<0x8000||ino>=0x9d00u||ino>=0x8000u+512u*pages[pid]))return ERROR;
        *handler(pid,i)=ino;
        return 0;
    case 42:return newpipe();
    }
    if(ARG>=NF||!SELF.fd[ARG])return ERROR;
    f=&table[SELF.fd[ARG]];
    switch(CALL) {
    case 3:case 4:return stream(f,CALL==4);
    case 6:detach(pid,ARG);return 0;
    case 19:
        if(f->type<FILEIN||*(u32*)DATA>fs->size(f->node))return ERROR;
        f->pos=*(u32*)DATA;return 0;
    case 90:case 41:return duplicate();
    }
    return ERROR;
}
#pragma code-name ("CODE")
#pragma code-name ("PROC")
#pragma code-name ("PROCEX")
#pragma code-name ("CODE")
static u8 start(char *name,u8 id) {
    if(!load(name,id,0))return 0;
    groups[id]=issuePid(id);taskHigh[id]=0;tasks[id].state=READY;
    if(stdinNode||fifoOut){
        redirectTask=id;
        if(extraCall(80)){
            finish(id,1);
            return 0;
        }
    }else{
        attach(id,INPUT,0);attach(id,OUTPUT,0);attach(id,OUTPUT,0);
    }
    return 1;
}
/* Un groupe reste résident dans les emplacements de swap. Au prompt
 * une passe est exécutée entre deux consultations du clavier. */
#pragma code-name ("PROC")
#pragma code-name ("PROC")
#pragma code-name ("PROCEX")
static void groupSignal(u8 sig) {
    u8 i;
    for(i=0;i<maxproc;i++)if(ttyGroup ? groups[i]==ttyGroup : (!focus||groups[i]==focus))signalTask(i,sig);
}
#pragma rodata-name(push,"DIAG")
static const char badSignal[]="BAD PID OR SIGNAL\n";
static const char badPipe[]="PIPE SOURCE DEST\n";
static const char stopped[]="STOPPED OR BLOCKED\n";
#pragma rodata-name(pop)
#pragma code-name ("PROC")
#pragma rodata-name ("PROCEX")
static const char busyMsg[]="JOB ACTIVE\n", noJob[]="NO JOB\n";
#pragma rodata-name ("RODATA")
#pragma code-name ("CODE")
#pragma code-name ("PROC")
static u8 manage(char *command) {
    u8 i,sig=15;
    if(signalTargets[TASKS]){
        for(i=0;i<maxproc;i++)if(signalTargets[i]){
            sig=signalTargets[i]-1;
            if(signalTask(i,sig)==ERROR){failed=1;text(badSignal);}
        }
        signalTargets[TASKS]=0;
        if(!groupPresent())background=0;
        else if(sig==18){background=1;}
    } else {
        if(!groupPresent()){failed=1;text(noJob);return 0;}
        if(*command){
            i=lookupPid(atoi(command));
            if(i==ERROR){failed=1;text(noJob);return 0;}
            focus=groups[i];
        }
        /* execute has already validated fg, bg or wait. Capture the operation before signaling. */
        sig=*line;
        if(sig!='w')groupSignal(18);
        background=sig=='b';
        return !background;
    }
    return 0;
}

/* With four slots, the remainder belongs to the shell even during exec.
 * Keep the full clear on expanded machines, including temporary limits. */
static void clearTasks(void){
    memset(tasks,0,bankCount==1?4*sizeof(Process):sizeof(tasks));
}

#pragma code-name ("PROCEX")
/* Une passe normale entre deux contrôles du premier plan. La table
 * des fichiers et les images des autres tâches restent intactes. */
static void joinJob(char *name,u8 pipeline){
    u8 i,k=0;
    if(pipeline==1||pipeline==2)goto busy;
    for(i=0;i<maxproc&&tasks[i].state;i++);
    if(i==maxproc)goto busy;

    memset(tasks+i,0,sizeof(Process));
    if(!start(name,i)){failed=shfail(name,reason);return;}
    taskQuantum[i]=RTC->nextQuantum;
    RTC->nextQuantum=0;
    background=1;
    if(pipeline==5){number(RTC->lastJob=publicPid[i]);emit(10);return;}
    front=i+1;
    inputPos=0;
    while(tasks[i].state==READY){
        k=REG(0xc000);
        if(k==0x83||k==0x9a){
            REG(0xc010)=0;
            signalTask(i,k==0x83?2:19);
        }
        schedule(name,4);
        if(!background)break;
    }
    front=0;
    if(!failed)failed=tasks[i].status;
    return;
busy:
    text(busyMsg);failed=1;
}
#pragma code-name ("PROC")
extern u8 sleepPending(void);
void schedule(char *name,u8 pipeline) {
    u16 turns=16384;
    u8 progress,active,result,blocked;
    char target[48];
#if TIMER
    u16 prior;
#endif
    char *reader="upper";
    direct=pipeline==6&&!groupPresent();
    if(pipeline==3||pipeline==7) {
        signalTargets[TASKS]=pipeline==7;
        focus=0;if(!manage(name))return;
        goto resume;
    }
    if(pipeline==4)goto resume;
    if(groupPresent()){joinJob(name,pipeline);return;}
    swapLimit=bankCount;
    ttyGroup=0;focus=0;borrowed=0;background=0;inputPos=0;
    if(pipeline==6)pipeline=0;
    if(pipeline==5) {background=1;pipeline=0;}
    if(pipeline==2) {
        reader=strchr(name,30);
        if(!reader)reader=strchr(name,' ');
        if(!reader){text(badPipe);failed=1;return;}
        *reader++=0;
    }
    head=tail=0;
    memset((void*)taskQuantum,RTC->nextQuantum,TASKS);
    RTC->nextQuantum=0;
    clearTasks();
    memset(table,0,sizeof(table));

    memset(fifoNodes,0,sizeof(fifoNodes));
    memset(rings,0,sizeof(rings));
    if(!start(name,0)||(pipeline&&!start(reader,1))) {
        if(tasks[0].state)name=reader;
        background=0;if(bankCount==64)maxproc=TASKS;clearTasks();failed=shfail(name,reason);return;
    }
    /* Une paire native hérite du tube sur stdout et stdin.
     * La commande sans argument garde la démo historique à $0309. */
    if(pipeline==2) {
        groups[1]=groups[0];
        detach(0,1);detach(1,0);
        rings[0].writers=rings[0].readers=1;
        if(attach(0,WRITER,0)!=1||attach(1,READER,0)!=0)goto error;
    }
    if(direct){
        direct=0;pid=0;active=progress=1;
        goto resident;
    }
    if(background){number(RTC->lastJob=publicPid[0]);emit(10);return;}
resume:
    do {
        if(!background) {
            result=REG(0xc000);
            if(result==0x83||result==0x9a) {
                REG(0xc010)=0;
                groupSignal(result==0x83?2:19);
                if(result==0x9a&&!ttyGroup){focus=0;background=1;text("STOPPED\n");return;}
            }
        }
        active=progress=0;
        for(pid=0;pid<maxproc;pid++) {
            if(focus && !background && groups[pid]!=focus)continue;
            if(SELF.state==STOP)active=1;
            if(SELF.state!=READY)continue;
            active=1;
            if(!--turns){failed=1;text("YIELD LIMIT\n");return;}
            /* Tester le délai sans relire 16 blocs pour une tâche endormie.
             * Le BRK original termine le délai une fois son image restaurée. */
            if(sleepPending()){progress=1;turns++;continue;}
            if(!swap(1,pid))goto error;
resident:
            if(RTC->started||RTC->active)sampleClock();
            if(taskAlarm[pid]&&expired(pid)){
                signalTask(pid,14);
                progress=1; /* A terminating signal also advances the scheduler. */
                if(SELF.state!=READY)continue;
            }
            if(SELF.pending && RESUME) {
                REG(0x9f08)=SELF.pending;
                *(u16*)0x9f09=*handler(pid,handlerIndex(SELF.pending));
                SELF.pending=0;wakeAt[pid]=0;
                if(SELF.retry){SELF.retry=0;RESULT=ERROR;}
            }
            if(!SELF.retry) {
                SELF.turns++;counters.dispatches++;
                runBank=mapped[pid];
                if(runBank)bankRuns++;
#if TIMER
                prior=(u16)irqTotal;
#endif
                run();progress=1;
#if TIMER
                prior=(u16)irqTotal-prior;
                SELF.irq+=prior;
                if(SELF.irq<prior)taskHigh[pid]++;
#endif
                /* The direct pair hook may change pid. Re-enter at resident
                 * for accounting, timer sampling and signal delivery.
                 * Only local tty output or a reservation may call
                 * service() while the current guest still owns AUX0. */
                if(REG(0x68fb) && keepGuest(pipeline || turns==1)){
                    if(CALL)RESULT=service();
                    turns--;
                    goto resident;
                }
                if(!RESUME){finish(pid,0);continue;}
            }
            inherit=0;
            blocked=0;
            caller=owners+pid;
            if((CALL==11 || (CALL==75 && !extraCall(75))) && validPath()) {
                memcpy(target,PATH,47);target[47]=0;
                direct=(!background&&!pipeline)?2:0;
                if(load(target,pid,CALL==75?2:1)) {
                    caller=0;
                    memset(SELF.handler,0,sizeof(SELF.handler));alarmFn[pid]=0;
                    SELF.pending=0;
                    if(direct){direct=0;if(!--turns)goto error;goto resident;}
                    continue;
                }
                caller=0;direct=0;result=ERROR;
            } else {
                result=service();
                /* Seuls les appels pouvant dormir interprètent 254.
                 * wait utilise un marqueur interne 1 (PID réservé). */
                if(CALL==7||CALL==63) blocked=result==1;
                else if(CALL==3||CALL==4||CALL==35) blocked=result==BLOCKED;
            }
            if(!SELF.state||SELF.state==ZOMBIE)continue;
            /* Réessai sans modification des registres ni du tampon. */
            if(SELF.retry&&blocked){if(CALL==35){progress=1;turns++;}continue;}
            SELF.retry=blocked;
            if(!SELF.retry){RESULT=result;progress=1;}
            /* Un appel BRK synchrone ne justifie pas un aller-retour
             * disque si le processus BRK est seul et au premier plan. */
            if(native[pid]&&!SELF.retry&&CALL!=2&&standalone(pipeline)){
                if(!--turns)goto error;
                goto resident;
            }
            if(!swap(2,pid))goto error;
            if(inherit){
                pid++;RESULT=0;
                if(!--turns)goto error;
                goto resident;
            }
        }
        if(background){
            if(!groupPresent())background=0;
            return;
        }
        if(active&&!progress){text(stopped);return;}
    } while(active);
    if(focus){focus=0;background=groupPresent();}
    /* Un lecteur peut fermer le tube avant la fin (head). */
    if(!failed)failed=(pipeline==2?tasks[1].status:tasks[0].status);
    if(!native[0])emit(10);return;
error:
    memset(leases,0,sizeof(leases));
    background=0;if(bankCount==64)maxproc=TASKS;clearTasks();
    failed=1;text("SWAP ERROR\n");
}

/* Only the resident gate calls this code. No calls into overwritten PROC. */
#pragma code-name ("EXSYS")
#pragma rodata-name ("EXSYS")
#include "extended.inc"
#pragma code-name ("POSIX")
#pragma rodata-name ("POSIX")
#include "posix.inc"
#pragma code-name ("RELOC")
#pragma rodata-name ("RELOC")
#include "reloc.inc"
