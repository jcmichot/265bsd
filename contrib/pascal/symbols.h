/* Each page contains 16 records of 32 bytes on the 65C02.
 * The top of each hash chain is a one-based symbol number.
 * Never retain a pointer across a second access to another page. */
#include <setjmp.h>
typedef struct {
    char name[16];
    unsigned short link, slot, lower, second, width, arity;
    unsigned char kind, type, depth, pending;
} Symbol;
static jmp_buf recovery;
static void fail_page(const char *msg)
{
    pass_error(msg);
    longjmp(recovery,1);
}
#ifdef PASCAL_X80
#define PAGE_ERROR fail_page
#include "fastalloc.h"
#include "faralloc.h"
static Store65 store;
static unsigned char *frames;
static Symbol *cache,*local;
static int resident, active=-1;
static unsigned *heads;
static void begin_symbols(void)
{
    fastinit();
    farinit(1);
    heads=fastalloc(512);
    frames=fastalloc(240);
    cache=fastalloc(512);
    if(!heads || !frames || !cache || sizeof(Symbol)!=32) fail_page("symbol memory");
    memset(heads,0,512);
    faropen(&store,"/tmp/.pas.sym",frames,2048);
    local=(Symbol*)fastmark();
}
static Symbol *sym(int i)
{
    int page;
    if(i<resident) return local+i;
    /* Grow the contiguous near prefix only until the first spill. */
    if(active<0 && i==resident && fastalloc(sizeof(Symbol))){
        resident++;
        return local+i;
    }
    page=(i-resident)>>4;
    if(page!=active){
        if(active>=0) page65(&store,2,active,cache);
        if(page<store.pages) page65(&store,1,page,cache);
        else memset(cache,0,512);
        active=page;
    }
    return cache+((i-resident)&15);
}
static void end_symbols(void)
{
    outs("SYMBOLS near ");dec80(resident,0);
    outs(" aux ");dec80(store.ram,0);
    outs(" v7 ");dec80(store.pages-store.ram,0);
    putchar(10);
    close65(&store);
}
#else
#include <stdlib.h>
static unsigned heads[256];
static Symbol *records;
static int capacity;
static void begin_symbols(void){}
static void end_symbols(void){free(records);}
static Symbol *sym(int i)
{
    if(i>=capacity){
        Symbol *p;
        capacity=i+64;
        p=realloc(records,capacity*sizeof(Symbol));
        if(!p) fail_page("symbol memory");
        records=p;
    }
    return records+i;
}
#endif
static unsigned bucket(const char *name)
{
    unsigned h=0;
    while(*name) h=h*31+*name++;
    return (h^(h>>8))&255;
}
