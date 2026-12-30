/* X80 only. The loader clears the entire window up to $c000; no
 * allocator metadata is stored in the user's blocks. Pointers remain
 * valid until the caller rolls back to an earlier mark or chains. */
extern char _BSS_RUN__,_BSS_SIZE__;
#define FASTBASE ((u16)&_BSS_RUN__+(u16)&_BSS_SIZE__)
static u16 fastTop;
static void fastinit(void){fastTop=FASTBASE;}
#define fastmark() fastTop
static void *fastalloc(u16 bytes){
    u16 old=fastTop;
    if(!bytes||old<FASTBASE||old>0xc000u||bytes>0xc000u-old)return 0;
    fastTop=old+bytes;
    return (void*)old;
}
static u8 fastrelease(u16 mark){
    if(mark<FASTBASE||mark>fastTop)return 0;
    fastTop=mark;return 1;
}
