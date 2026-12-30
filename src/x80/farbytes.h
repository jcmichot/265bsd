/* Byte-granular front end for the X80 far allocator. Addresses are
 * offsets within one arena. Only the working page is in MAIN. Supply
 * a frame directory with at least 'limit' bytes, as for faropen().
 * No scratch I/O occurs until the first page eviction. */
#include "faralloc.h"
#define FAR_NONE 0xffffffffUL
typedef struct {
    Store65 store;
    u32 top;
    u8 active,dirty,cache[512];
} FarBytes;

static void farstart(FarBytes *a,char *path,u8 *map,u8 limit){
    faropen(&a->store,path,map,limit);
    a->top=0;a->active=255;a->dirty=0;
}
static u32 farbytes(FarBytes *a,u32 size){
    u32 base=a->top;
    if(!size||size>((u32)a->store.limit<<9)-base)return FAR_NONE;
    a->top+=size;
    return base;
}
static u8 farrelease(FarBytes *a,u32 mark){
    if(mark>a->top)return 0;
    /* Reuse allocated frames within this arena. As with fastalloc,
     * reused space is uninitialised until written by its owner. */
    a->top=mark;
    return 1;
}
static void farselect(FarBytes *a,u8 page){
    if(a->active==page)return;
    if(a->dirty)page65(&a->store,2,a->active,a->cache);
    a->active=255;a->dirty=0;
    if(page<a->store.pages)page65(&a->store,1,page,a->cache);
    else{
        /* Materialise gaps in order so V7 never needs sparse writes.
         * Never expose another user's old RAMWorks contents. */
        memset(a->cache,0,512);
        while(a->store.pages<page)
            page65(&a->store,2,a->store.pages,a->cache);
    }
    a->active=page;
}
static u8 farspan(FarBytes *a,u32 at,void *buf,u16 size,u8 put){
    u16 off,n;
    char *p=buf;
    if(at>a->top||size>a->top-at)return 0;
    while(size){
        off=(u16)at&511;
        n=512-off;if(n>size)n=size;
        farselect(a,at>>9);
        if(put){memcpy(a->cache+off,p,n);a->dirty=1;}
        else memcpy(p,a->cache+off,n);
        p+=n;at+=n;size-=n;
    }
    return 1;
}
#define farread(a,pos,buf,n) farspan(a,pos,buf,n,0)
#define farwrite(a,pos,buf,n) farspan(a,pos,buf,n,1)
static void farend(FarBytes *a){
    /* All data are temporary. Drop the last dirty page without I/O.
     * farinit resets the shared physical cursor after all arenas end. */
    close65(&a->store);
    a->top=0;a->active=255;a->dirty=0;
}
