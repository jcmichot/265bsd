/* Éditeur de liens V7/65. Première passe pour les définitions globales,
 * seconde passe pour les références, y compris les octets haut et bas. */
#include "archive.h"
#include "obj.h"
#include <setjmp.h>
#define MAXTEXT 32768UL
#define BLOCK 512u
/* The linker runs after the parser has released its pages. Borrow only
 * $4000..$5fff in auxiliary banks 1 and 2, outside process save areas. */
static u8 window[512],queued,capacity;
static u16 filled,outputIno;
#ifdef PCCWIN
static u32 offset;
#else
static u16 offset;
#endif
static char *created;
typedef struct {u16 ino,at,base;Exec h;} Unit;
#ifdef BANK_LINK
static Unit units[40];
#else
static Unit *units; /* one page, allocated once in MAIN */
#endif

static u8 useC;
#ifdef BANK_LINK
static u8 nu;
#else
static u16 nu;
#define LINK_GLOBALS
#endif
#ifdef BANK_LINK
static u8 shared,parts;
static u16 recursive;
static u16 payload;
#define OWNER ((u8*)0x0e00)
#define FIRST ((u8*)0x0f00)
#define PAGES ((u8*)0x0f40)
/* Indexed by global symbol number. Zero means an ordinary function. */
#else
static u8 cleanup;
/* Only undefined externals can request a member of an indexed library. */
static u16 unresolved;
#endif
static u16 length;
static jmp_buf jump;
static void die(const char *msg){
    outs("ld: ");puts80(msg);longjmp(jump,1);
}
static void fetch(u16 ino,u32 at,void *buf,u16 n){
    if(n&&vol->read(ino,at,buf,n)!=n)die("short read");
}
#define PAGE_ERROR die
#include "sympage.h"
#ifndef BANK_LINK
#include "ldunits.h"
#endif
#define ng count65
#define lookup(name) search65(name,0)
#define GLOBAL(id) entry65(id,0)
static u16 nameStart;
/* The object is its own backing store. Always reset nameStart when
 * switching files, including archive members at different offsets. */
static Name65 *readName(Unit *u,u16 id){
    u16 count=(u->h.syms-6)/16;
    u16 first=id&0xffe0;
    Name65 *s;
    if(id>=count)die("bad symbol index");
    if(first!=nameStart){
        fetch(u->ino,16UL+u->at+u->h.codeSize+u->h.reloc+first*16,
              names65,(count-first>32?32:count-first)*16);
        nameStart=first;
    }
    s=names65+(id&31);
    if(!s->name[0]||s->name[12]||!s->type||!strchr("TtUA",s->type))die("bad symbol");
    if((s->type=='T'||s->type=='t')&&s->value>u->h.codeSize+u->h.bss)
        die("bad offset");
    return s;
}
static void includeUnit(u16 ino,u16 at,u32 size,u8 library){
    Unit tmp;
    Exec *h=&tmp.h;
    u16 i,j,n;
    u8 wanted=!library;
    Name65 *s;
#ifdef BANK_LINK
    for(i=0;i<nu;i++)if(units[i].ino==ino&&units[i].at==at)return;
#else
    /* A previously selected archive member cannot define a still
     * unresolved symbol. Only explicit inputs need a duplicate check. */
    if(!library)for(i=0;i<nu;i++){
        Unit *previous=unitAt(i);
        if(previous->ino==ino && !previous->at)return;
    }
#endif
    tmp.ino=ino;tmp.at=at;tmp.base=length;
    fetch(ino,at,h,16);
    if(h->magic!=OMAGIC||(h->flags!=OBJ65&&h->flags!=(OBJ65|CRT65))||
       !(h->codeSize|h->data|h->bss)||h->syms<6||h->syms>MAXSYM*16+6||
       (h->syms-6)%16||h->reloc%6||h->reloc>MAXREL*6||
       16UL+h->codeSize+h->data+h->reloc+h->syms!=size)die("bad object");
    if((u32)h->codeSize+h->data+h->bss>MAXTEXT)die("object too large");
    h->codeSize+=h->data; /* longueur matérialisée du module */
    nameStart=65535u;
    n=(h->syms-6)/16;
    if(library)for(i=0;i<n;i++){
        s=readName(&tmp,i);
        if(s->type!='T')continue;
        j=lookup(s->name);
        if(j<ng&&GLOBAL(j)->type=='U'){wanted=1;break;}
    }
    if(!wanted)return;
#ifdef BANK_LINK
    if(nu==40)die("too many objects");
    if(!shared){
        u16 size65=h->codeSize+h->bss;
        if(size65>12288||payload+size65>65024UL||payload>65024u-size65)
            die("bank window exceeded");
        FIRST[nu]=payload>>9;
        PAGES[nu]=(size65+511)>>9;
        payload+=((u16)PAGES[nu])<<9;
        tmp.base=4096;
        parts++;
    }else if(h->codeSize+h->bss>4096-length)die("resident overflow");
#else
    if((u32)length+h->codeSize+h->bss>MAXTEXT)die("link limit");
#endif
    if(h->flags&CRT65)useC=1;
    for(i=0;i<n;i++){
        Name65 *g;
        s=readName(&tmp,i);
        if(s->type!='T'&&s->type!='U')continue;
        j=search65(s->name,1);
#ifdef BANK_LINK
        if(j>=256)die("bank export limit");
        if(s->type=='T')OWNER[j]=nu;
#endif
        g=entry65(j,1);
        if(g->type=='T'){
            if(s->type=='T')die("duplicate definition");
            continue;
        }
#ifndef BANK_LINK
        if(g->type=='U'){
            if(s->type=='T')unresolved--;
        }else if(s->type=='U')unresolved++;
#endif
        *g=*s;
        if(g->type=='T')g->value+=tmp.base;
    }
#ifndef BANK_LINK
    *unitAt(nu)=tmp;
    unitDirty=1;
    nu++;
#else
    units[nu++]=tmp;
    if(!shared)return;
#endif
    length+=h->codeSize+h->bss;
}
/* Charger uniquement les membres demandés par un symbole non résolu. */
static void indexed(u16 ino,u32 end,u32 size){
    u16 before;
    u16 i;
    u16 off;
    ArHeader ar;
    u32 n;
    struct {char name[14];u16 at;} rec;
#ifndef BANK_LINK
    u16 remaining;
#endif
    if(size>end-28||size%16)die("bad archive index");
    do{
        before=nu;
        for(off=28;off<28+size;off+=16){
#ifdef BANK_LINK
            fetch(ino,off,&rec,16);
#else
            if(!unresolved)return;
            /* The output window is idle until pass two. Read up to 32
             * index records together. includeUnit uses names65, not window. */
            if(!((off-28)&511)){
                remaining=28+size-off;
                fetch(ino,off,window,remaining>BLOCK?BLOCK:remaining);
            }
            memcpy(&rec,window+((off-28)&511),16);
#endif
            if(rec.name[13]||rec.at<28+size||rec.at+26UL>end)die("bad index");
            i=lookup(rec.name);
            if(i==ng||GLOBAL(i)->type!='U')continue;
            fetch(ino,rec.at,&ar,26);n=long7(ar.size);
            if(n>end-rec.at-26)die("bad member");
            includeUnit(ino,rec.at+26,n,1);
        }
    }while(nu!=before);
}
static void input(char *file){
    u16 ino=vol->find(file),magic,at;
    u32 end,n;
    u16 before;
    ArHeader ar;
    if(!ino)die(file);
    end=vol->size(ino);
    fetch(ino,0,&magic,2);
    if(magic!=AR_MAGIC){includeUnit(ino,0,end,0);return;}
    if(end>65535UL)die("archive too large");
    if(end>=28){
        fetch(ino,2,&ar,26);
        if(!memcmp(ar.name,"__.SYMDEF",10)){indexed(ino,end,long7(ar.size));return;}
    }
#ifdef BANK_LINK
    die("archive needs ranlib");
#else
    do{
        before=nu;at=2;
        while(at<end){
            fetch(ino,at,&ar,sizeof(ar));n=long7(ar.size);
            if(!n||n>65535UL||at+26UL+n+(n&1)>end)die("bad archive");
            at+=26;includeUnit(ino,at,n,1);at+=n+(n&1);
        }
    }while(nu!=before);
#endif
}
#ifdef PCC32
/* The logical BRK32 stream starts after a 16-byte a.out header.
 * Carry its displacement across writes so each 512-byte chunk touches
 * only one V7 block. Flush before a header patch or overlay seek. */
static u8 alignedPage[BLOCK],aligning;
static void startPages(Exec *header){
    memcpy(alignedPage,header,16);
    aligning=1;
}
static void finishPages(void){
    if(vol->write(outputIno,offset-16,alignedPage,16)!=16)die("write tail");
    aligning=0;
}
#endif
static void send(void *p,u16 n){
#ifdef PCC32
    if(aligning){
        if(n!=BLOCK)die("unaligned payload");
        memcpy(alignedPage+16,p,BLOCK-16);
        if(vol->write(outputIno,offset-16,alignedPage,BLOCK)!=BLOCK)die("write page");
        memcpy(alignedPage,(u8*)p+BLOCK-16,16);
        offset+=BLOCK;
        return;
    }
#endif
    if(n&&vol->write(outputIno,offset,p,n)!=n)die("write failed");
    offset+=n;
}
#ifdef PCC32
/* The AUX writer sees the final relocated blocks in address order,
 * regardless of whether drain() buffered them through RAMWorks. */
static void emitBlock(void);
#else
#define emitBlock() send(window,BLOCK)
#endif
static void transfer(u8 op,u8 index){
    u8 bank=os->monitor->bankmap[1+(index>>4)];
    os->aux(op,bank,0x40+2*(index&15),window);
}
static void drain(void){
    u8 i;
    for(i=0;i<queued;i++){
        transfer(1,i);
        emitBlock();
    }
    queued=0;
}
static void complete(void){
    if(!capacity)emitBlock();
    else{
        transfer(2,queued++);
        if(queued==capacity)drain();
    }
    filled=0;
}
/* Relocations are ordered by output position. Preserve just the high
 * byte when a word straddles the boundary of the output window. */
#define RECORDS ((Rel65*)0x0c00)
/* Only cache final addresses. The addend and byte selection belong
 * to the relocation, and symbol indices are local to one unit. */
#if !defined(BANK_LINK) && !defined(PCCWIN)
#define CACHE_ADDR
static u16 cachedId[16], cachedAddr[16];
#endif
static void relocateUnit(Unit *u,u16 origin){
    u16 i=0,total=u->h.reloc/6,limit=0,previous=0;
    u16 pos=0,amount,readSize;
    u8 carry=0,high=0;
    Rel65 *r=RECORDS;
#ifdef CACHE_ADDR
    u8 slot;
    memset(cachedId,0xff,sizeof(cachedId));
#endif
    nameStart=65535u;
    while(pos<u->h.codeSize+u->h.bss){
        amount=u->h.codeSize+u->h.bss-pos;
        if(amount>BLOCK-filled)amount=BLOCK-filled;
        readSize=pos<u->h.codeSize?u->h.codeSize-pos:0;
        if(readSize>amount)readSize=amount;
        fetch(u->ino,u->at+16+pos,window+filled,readSize);
        memset(window+filled+readSize,0,amount-readSize);
        if(carry){window[filled]=high;carry=0;}
        while(i<total){
            Name65 *s;
            u16 id,value,delta;
            u8 kind;
            if(i==limit){
                r=RECORDS;
                limit=i+(total-i>85?85:total-i);
                fetch(u->ino,16UL+u->at+u->h.codeSize+i*6,RECORDS,(limit-i)*6);
            }
            /* Keep this record across output block boundaries. */
            kind=r->kind&3;
            if(r->pos<previous||kind==3||r->pos>=u->h.codeSize||
               (!kind&&r->pos+1>=u->h.codeSize))die("bad relocation");
            if(r->pos>=pos+amount)break;
            id=r->index|((u16)(r->kind>>2)<<8);
#ifdef CACHE_ADDR
            slot=id&15;
            if(cachedId[slot]==id){
                value=cachedAddr[slot];
                goto resolved;
            }
            cachedId[slot]=id;
#endif
            s=readName(u,id);
            value=0;
#ifdef BANK_LINK
            /* The defining module must see the same resident word as
             * every importer, including high/low address operands. */
            if(s->type=='T'){
                id=lookup(s->name);
                if(id<ng&&((OWNER[id]&128)||id==recursive))s=GLOBAL(id);
                else value+=u->base;
            }else
#endif
            if(s->type=='U'){
                id=lookup(s->name);
                if(id==ng)die(s->name);
                s=GLOBAL(id);
            }else if(s->type!='A')value+=u->base;
            value+=s->value;
            if(s->type!='A')value+=origin;
#ifdef CACHE_ADDR
            cachedAddr[slot]=value;
resolved:
#endif
            value+=r->add;
            delta=r->pos-pos;
            window[filled+delta]=kind==2?value>>8:value;
            if(!kind){
                high=value>>8;
                if(++delta==amount)carry=1;
                else window[filled+delta]=high;
            }
            previous=r->pos+(kind?1:2);
            ++r;
            ++i;
        }
        filled+=amount;pos+=amount;
        if(filled==BLOCK)complete();
    }
}
#ifdef BANK_LINK
#include "banklink.inc"
#elif defined(PCC32)
#include "ld32.inc"
#elif defined(PCCWIN)
#include "ldwin.inc"
#else
#include "ldmodel.inc"
int program(int argc,char **argv){
    u16 i,j;
    u8 heap=0,strip=0,module=0,overlay=0,classic=0;
    u16 origin,entry,crt,count;
    char *dest="a.out";
    Exec h;
    begin65();
    if(setjmp(jump)){endUnits();if(created)vol->unlink(created,0);if(cleanup)vol->unlink("/tmp/.pcc.o",0);return 1;}
    beginUnits();
    if(argc>=7&&EQ(argv[1],"-P")&&EQ(argv[2],"-o")&&EQ(argv[5],"/tmp/.pcc.o"))cleanup=1;
    for(i=1+cleanup;i<argc;i++){
        if(EQ(argv[i],"-o")&&i+1<argc)dest=argv[++i];
        else if(EQ(argv[i],"-s"))strip=1;
        else if(EQ(argv[i],"-K"))classic=1;
        else if(EQ(argv[i],"-X")){overlay=1;strip=1;}
        else if(EQ(argv[i],"-M")){module=1;strip=1;}
        else if(EQ(argv[i],"-R"))runtime=1;
        else if(EQ(argv[i],"-H")&&i+1<argc)heapMin=number65(argv[++i]);
        else if(EQ(argv[i],"-S")&&i+1<argc){
            stackMin=number65(argv[++i]);if(!stackMin)die("zero stack");
        }
        else if(EQ(argv[i],"-B")&&i+1<argc)bank=variant(argv[++i],&aux,1);
        else if(EQ(argv[i],"-F")&&i+1<argc){
            front=variant(argv[++i],&foreground,0);runtime=1;
        }
        else input(EQ(argv[i],"-lcurses")?"/lib/libcurses.a":EQ(argv[i],"-lc")?"/lib/libc.a":argv[i]);
    }
    if(!nu||vol->find(dest))die("need objects and new output");
    for(i=0;i<ng;i++)if(GLOBAL(i)->type=='U'){outs("undefined ");die(GLOBAL(i)->name);}
    if((module&&overlay)||((module||overlay)&&useC))die("incompatible ABI");
    if(module&&length>7168)die("module exceeds host window");
    if(overlay&&length>20480u-3)die("overlay exceeds 20K");
    /* WIP10 runtime objects have absolute references into classic X80. */
    if(overlay&&length>16381u&&lookup("_pasbody")!=ng&&lookup("_pend")!=ng)
        die("Pascal runtime exceeds 16K");
    if(classic&&(module||overlay||useC||bank||runtime||length>7168))
        die("BRK needs classic startup and <=7168 bytes");
    if(useC&&length>8192)die("C65 stack overlap");
    /* Classic PCC uses the CPU stack. A memory declaration requests
     * the same reserved window and limits as the host linker. */
    policy=bank||runtime||heapMin||stackMin;
    if(!stackMin)stackMin=256;
    /* Restore the separators consumed by X80 argv before chaining.
     * ld32 re-reads the objects with the AUX libc and its own startup. */
    if(!classic&&!module&&!overlay&&!useC&&!runtime&&!bank&&
       ((u32)length+heapMin+stackMin>(policy?6912:7424))&&
       (cleanup||unitAt(0)->ino==vol->find("/lib/crt0.o"))){
        endUnits();
        for(i=2;i<argc;i++)argv[i][-1]=' ';
        os->command="/bin/ld32";os->monitor->m->refresh=7;
        return 0;
    }
    if(policy){
        if(module||overlay||useC)die("incompatible model");
        strip=1;
    }else if(!module&&!overlay&&!useC){
        if(length>7424)die("need -B BRK32");
        if(cleanup||unitAt(0)->ino==vol->find("/lib/crt0.o"))strip=1;
        /* Debug symbols otherwise occupy writable process memory. */
        if(lookup("_malloc")!=ng || lookup("_calloc")!=ng ||
           lookup("_realloc")!=ng || lookup("_brk")!=ng ||
           lookup("_sbrk")!=ng || lookup("_xmalloc")!=ng || lookup("_xmallocram")!=ng)heap=strip=1;
        if(length+ng*16UL+6>7424)strip=1;
    }
    /* Preserve addresses of small existing modules. Large modules can
     * borrow the region immediately above the host's checked BSS. */
    origin=module?(length>6144?0xa400:0xa800):overlay?(length>16381u?0x7003:0x8003):useC?0x9800:0x8000;
    capacity=*os->banks>=3?32:*os->banks>=2?16:0;
    memset(&h,0,sizeof(h));h.magic=OMAGIC;h.entry=0x8000;
    h.codeSize=length;
    if(ng>MAXSYM)strip=1; /* a.out debug trailer is a single 16-bit field */
    if(!strip&&ng)h.syms=ng*16+6;
    if(module||overlay){
        /* Legacy modules can define an unrelated _xstart. Only the PCC
         * foreground startup owns this alternate entry convention. */
        j=overlay?lookup("_xstart"):ng;
        if(j==ng||unitAt(0)->ino!=vol->find("/lib/crtx80.o"))j=lookup("_main");
        if(j==ng||GLOBAL(j)->type!='T')die("module needs main");
        entry=GLOBAL(j)->value+origin;
        /* Reject a main symbol inside uninitialised storage. */
        for(i=0;i<nu;i++)if(GLOBAL(j)->value>=unitAt(i)->base&&
            GLOBAL(j)->value<unitAt(i)->base+unitAt(i)->h.codeSize)break;
        if(i==nu)die("invalid module entry");
        if(overlay){h.entry=origin-3;h.codeSize+=3;h.flags=A_CALL;}
        else{h.entry=entry;h.flags=0x1000;}
    }else if(useC){
        j=lookup("main");if(j==ng)die("missing main");
        entry=GLOBAL(j)->value+origin;crt=vol->find("/lib/crt65");if(!crt)die("crt65");
        h.flags=A_CALL;h.codeSize+=6144;
    }else if(policy){
        choose(&h);
    }else{
        /* Le chargeur BRK charge une image contiguë sans section supplémentaire. */
        /* Reserve a private environment only for programs that use it. */
        if(lookup("_envptr")!=ng || lookup("_getenv")!=ng || lookup("_setenv")!=ng ||
           lookup("_putenv")!=ng || lookup("_unsetenv")!=ng ||
           lookup("_execve")!=ng){
            if(length>6912)die("environment exceeds image");
            h.bss=512;h.syms=0;strip=heap=1;
        }
        if(heap)h.flags=A_PROC;
        h.codeSize+=h.syms;h.syms=0;
    }
    outputIno=os->save(dest,&h,16,0);if(!outputIno)die("create");offset=16;
    created=dest;
    if(runtime){
        if(front)copyVariant(front,foreground.codeSize+foreground.data);
        else send("",1);
        send(&meta,sizeof(meta));
    }else if(large)goto alternate;
    if(overlay){
        /* Start the relocation window at file offset zero. The header
         * and jump are part of the first physical block; origin still
         * addresses the first program byte after the jump. */
        memcpy(window,&h,16);
        window[16]=0x4c;W(window+17)=entry;
        filled=19;offset=0;
    }
    if(useC){
        for(j=0;j<12;j++){
            fetch(crt,j*512,names65,j==11?254:512);
            if(j==11){W((u8*)names65+254)=entry;memset((u8*)names65+256,0,256);}
            send(names65,512);
        }
    }
    for(i=0;i<nu;i++)relocateUnit(unitAt(i),origin);
    /* Preserve a partial tail while the transfer buffer drains. */
    if(filled)memcpy(names65,window,filled);
    drain();
    if(filled)send(names65,filled);

    if(!strip&&ng){
        for(i=0;i<ng;i++){
            * (names65+(i&31))=*GLOBAL(i);
            names65[i&31].value+=origin;
            if((i&31)==31||i+1==ng)send(names65,16*((i&31)+1));
        }
        count=ng;send("N65!",4);send(&count,2);
    }
alternate:
    if(large)copyVariant(bank,4096+aux.reloc);
    endUnits();
    if(!module&&!os->chmodx(outputIno))die("chmod");
    if(cleanup)vol->unlink("/tmp/.pcc.o",0);
    return 0;
}

#endif
