/* Paginated records for an exclusive foreground X80 compiler pass.
 * The BSD 0.27.14 allocator uses RAMWorks windows and falls back to V7
 * scratch files on a base 128 KiB machine. Cache pointers are borrowed
 * until the next table access; never keep them across another lookup. */
#include <setjmp.h>
static jmp_buf table_trap;
static void table_fault(const char *why)
{
    puts80(why);
    longjmp(table_trap,1);
}
#define PAGE_ERROR table_fault
#include "faralloc.h"
#include "fastalloc.h"

typedef struct {
    Store65 store;
    unsigned int stride, perpage;

} FarTable;
static FarTable *active_table;
static unsigned int active_page;
/* A read miss never writes back a clean page. */
static unsigned char table_dirty;
static unsigned char *table_cache;

static void table_open(FarTable *t,char *path,unsigned int stride,unsigned char *map,unsigned int pages)
{
    t->stride=stride;t->perpage=512/stride;
    faropen(&t->store,path,map,pages);
}
static void table_flush(void)
{
    if(active_table&&table_dirty)page65(&active_table->store,2,active_page,table_cache);
}
static void *table_at(FarTable *t,unsigned int id)
{
    unsigned int page=id/t->perpage,off=(id%t->perpage)*t->stride;
    if(page>=t->store.limit)table_fault("f77sem: arena full");
    if(active_table!=t||active_page!=page){
        table_flush();
        active_table=0;
        if(page<t->store.pages)page65(&t->store,1,page,table_cache);
        else{
            memset(table_cache,0,512);
            while(t->store.pages<page)page65(&t->store,2,t->store.pages,table_cache);
        }
        active_table=t;active_page=page;table_dirty=0;
    }
    return table_cache+off;
}
static void *table_write(FarTable *t,unsigned int id)
{
    void *p=table_at(t,id);
    table_dirty=1;
    return p;
}
static void table_close(FarTable *t)
{
    /* Temporary data: discard the final dirty page rather than writing it. */
    if(active_table==t)active_table=0;
    close65(&t->store);
}
