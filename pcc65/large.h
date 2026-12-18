/* Extended representation. Indices 0..6 retain their primitive meanings.
 * A page holds 64 records. No pointer into a page survives a cache miss. */
typedef struct { u16 op,l,r,extra; } Large;
typedef struct { u16 count,root; u8 first,wide,extra; } TreeInfo;
#define INFO ((TreeInfo*)0x7580)
#define TAIL ((Large*)0x7100)
#define OLD ((Large*)0x7300)
#if defined(BIGTREE) || defined(GEN16)
static u8 oldPage,dirty;

static PROC syncOld()
{
    u8 p=oldPage;
    if(!dirty)return;
    if(p<STORE->ram)os->aux(2,PHYSICAL(p),ADDRESS(p),OLD);
    else if(vol->write(STORE->ino,(p-STORE->ram)*((u16)512),OLD,512)!=512)
        error65("tree write");
    dirty=0;
}

static Large *largeAt(id)
u16 id;
{
    u8 page=INFO->first+(id>>6);
#ifdef GEN16
    if(id>INFO->count)error65("bad node");
#else
    if(page==STORE->count)return TAIL+(id&63);
#endif
    if(oldPage!=page){
        syncOld();
        sourceBlock(page,(char*)OLD);
        oldPage=page;
    }
    return OLD+(id&63);
}

static PROC setExtra(id,value)
u16 id;
u16 value;
{
    largeAt(id)->extra=value;
    if(INFO->first+(id>>6)!=STORE->count)dirty=1;
}
#endif
