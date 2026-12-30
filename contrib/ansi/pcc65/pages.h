/* Shared across overlays. Page numbers are logical, never hardware banks.
 * Use $4000..$5fff in banks 1..4 and $a000..$bfff thereafter, away from RAM disk (bank 0),
 * V7 cache, saved process images and parser tables. Overflow goes to V7.
 * The file contains just the suffix, so it needs no sparse-file support. */
typedef struct { u16 ino; u8 count,ram,treeStart; } PageStore;
#define STORE ((PageStore*)(PCC_STATE+0x4b0u))
#define SPOOL PCC_SPOOL
static PROC freePages()
{
    if(STORE->ino&&vol->find(SPOOL)==STORE->ino)vol->unlink(SPOOL,0);
    STORE->ino=0;
}
/* The task swap area starts at $6000 and must never be touched. */
#define PHYSICAL(p) os->monitor->bankmap[1+((p)>>4)]
#define ADDRESS(p) (((p)<64?0x40:0xa0)+2*((p)&15))
static PROC sourceBlock(page, buf)
u8 page;
char *buf;
{
    u16 n;
    if(page>=STORE->count){*buf=0;return;}
    if(page<STORE->ram){
        os->aux(1,PHYSICAL(page),ADDRESS(page),buf);
    }else{
        n=vol->read(STORE->ino,(page-STORE->ram)*((u16)512),buf,512);
        if(!n||(n!=512&&page+1!=STORE->count))PAGE_ERROR("source read");
        if(n<512)buf[n]=0;
    }
}
#if defined(PCC_DRIVER) || defined(PASS_ONE)
/* K&R variant: the logical handle is a page number; allocate a dense
 * RAM prefix before appending to the spool. STORE crosses exec passes. */
static u8 spoolalloc(n)
u16 n;
{
    u8 p=STORE->count;
    /* The last page of a 65535-byte file has room for 511 bytes. */
    u8 diskpage=p>=STORE->ram?p-STORE->ram:0;
    if(p==255||n>512||diskpage>127||(diskpage==127&&n==512))
        PAGE_ERROR("spool limit");
    STORE->count++;
    return p;
}
static PROC savePage(buf, n)
char *buf;
u16 n;
{
    u8 p=spoolalloc(n);
    if(p<STORE->ram){
        os->aux(2,PHYSICAL(p),ADDRESS(p),buf);
    }else if(!STORE->ino){
        if(vol->find(SPOOL))PAGE_ERROR("reserved /tmp/.pca.i");
        STORE->ino=os->save(SPOOL,buf,n,0);
        if(!STORE->ino)PAGE_ERROR("source spool");
    }else if(vol->write(STORE->ino,(p-STORE->ram)*((u16)512),buf,n)!=n)PAGE_ERROR("spool full");
}
#endif
