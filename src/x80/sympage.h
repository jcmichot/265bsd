#ifdef BANK_LINK
/* Sequentially allocated pages. The link editor keeps banks 1 and 2
 * for output. Use the same safe windows as PCC in banks 3 through 15.
 * The file contains only the suffix, with no holes on V7. */
typedef struct { char *path; u16 ino; u8 first,ram; } Store65;
static Store65 table65;
static void open65(Store65 *s,char *path,u8 first,u8 end){
    u8 banks=*os->banks;
    s->path=path;
    s->first=first;
    if(banks>end)banks=end;
    s->ram=banks>first?(banks-first)*16:0;
}
static void close65(Store65 *s){
    if(s->ino)vol->unlink(s->path,0);
    s->ino=0;
}
static void page65(Store65 *s,u8 op,u8 number,void *buf){
    u8 bank=s->first+(number>>4);
    u32 pos;
    if(number<s->ram){
        os->aux(op,os->monitor->bankmap[bank],
                (bank<5?0x40:0xa0)+2*(number&15),buf);
        return;
    }
    pos=(u32)(number-s->ram)<<9;
    if(!s->ino){
        if(op==1||vol->find(s->path))PAGE_ERROR("scratch unavailable");
        s->ino=vol->create(s->path,0);
        if(!s->ino)PAGE_ERROR("scratch create");
    }
    if((op==1?vol->read(s->ino,pos,buf,512):
              vol->write(s->ino,pos,buf,512))!=512)PAGE_ERROR("scratch I/O");
}
#else
#include "fastalloc.h"
#include "faralloc.h"
static Store65 table65;
/* $7100..72ff is the current name buffer. The map follows it and
 * expires before the next X80 command or the next PCC pass. */
static void begin65(void){
    fastinit();
    farinit(3);
    faropen(&table65,"/tmp/.ld.sym",(u8*)0x7300,2341);
}
#endif
/* Each 512-byte page stores 28 names and their hash-chain links.
 * Index zero terminates a chain, so links store the real index plus one.
 * A returned pointer is valid only until the next table access. */
typedef struct {Name65 name[28];u16 link[28];} Bucket65;
static u16 heads65[256],count65;
#ifdef LINK_GLOBALS
/* The combined link namespace is independent of each object's
 * on-disk symbol trailer. Zero terminates a one-based hash chain. */
static u16 active65=65535u;
#else
static u8 active65=255;
#endif
static u8 dirty65;
#define BUCKET ((Bucket65*)0x0a00)
#ifdef ASSEMBLER_CACHE
/* Pin the first bucket in MAIN when space allows. The usual $0a00
 * window serves subsequent pages, with a dense suffix in faralloc.
 * New names must start zeroed, including trailer padding bytes. */
static Bucket65 *extra65,*current65;
static u16 base65=65535u;
static u8 slot65;
static Name65 *entry65(u16 id,u8 writing){
    u8 number;
    if(id<28&&extra65){
        current65=extra65;
        slot65=id;
        return extra65->name+id;
    }
    current65=BUCKET;
    if(id<base65||id-base65>=28){
        number=id/28;
        base65=(u16)number*28;
        if(extra65)--number;
        if(dirty65)page65(&table65,2,active65,BUCKET);
        if(id==count65&&id==base65)memset(BUCKET,0,512);
        else page65(&table65,1,number,BUCKET);
        active65=number;dirty65=0;
    }
    if(writing)dirty65=1;
    slot65=id-base65;
    return &BUCKET->name[slot65];
}
#define CHAIN65(id) current65->link[slot65]
#else
static Name65 *entry65(u16 id,u8 writing){
#ifdef LINK_GLOBALS
    u16 number;
#else
    u8 number;
#endif
#ifndef BANK_LINK
    /* Avoid software division on hits in the first symbol page. */
    if(id<28&&!active65){
        if(writing)dirty65=1;
        return BUCKET->name+id;
    }
#endif
    number=id/28;
    if(number!=active65){
        if(dirty65)page65(&table65,2,active65,BUCKET);
        if(id==count65&&!(id%28))memset(BUCKET,0,512);
        else page65(&table65,1,number,BUCKET);
        active65=number;dirty65=0;
    }
    if(writing)dirty65=1;
    return &BUCKET->name[id%28];
}
#define CHAIN65(id) BUCKET->link[(id)<28?(id):(id)%28]
#endif
#ifdef ASSEMBLER_CACHE
/* search65 only scans the lexer's current word. Its returned entry
 * lives until the next bucket lookup. */
u8 wordHash(void);
static Name65 *resolved65;
#endif
static u16 search65(char *name,u8 create){
#ifdef ASSEMBLER_CACHE
    static u8 hash;
    static u16 link,id;
    hash=wordHash();
#else
    u8 hash=0;
    u16 link,id;
    char *p=name;
    Name65 *resolved65;
    while(*p)hash=hash*33+*p++;
#endif
    link=heads65[hash];
    while(link){
        id=link-1;
        resolved65=entry65(id,0);
        if(!strcmp(resolved65->name,name))return id;
        link=CHAIN65(id);
    }
    if(!create)return count65;
#ifdef LINK_GLOBALS
    if(count65==65535u)PAGE_ERROR("global symbol ID overflow");
#else
    if(count65==MAXSYM)PAGE_ERROR("symbol table exceeds a.out");
#endif
    id=count65;
    resolved65=entry65(id,1);
    strcpy(resolved65->name,name);
    resolved65->type='?';
    CHAIN65(id)=heads65[hash];
    heads65[hash]=++count65;
    return id;
}

