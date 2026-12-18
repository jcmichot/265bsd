/* BSD65 adapter for V7 read/fseek. Keep one block for short reads
 * and use the same spool layout as more for long shell pipes. */
#include "lib.h"
static u16 source,available,indexIn;
static u32 position,limit;
static u8 page[512];

/* Device inodes match the /dev entries exposed by the VFS.
 * Restore the selector even if the secondary disk is missing. */
static u8 diskPage(u16 block){
    u8 saved=*os->drive,ok;
    *os->drive=source>=fdFirst?fdSelect(source):source==32771u?0:source==32772u?128:(u8)(source-32772u);
    ok=os->block(1,block,page);
    *os->drive=saved;
    return ok;
}

static int openInput(const char *name){
    if(!name){
        if(!*os->input)return 0;
        limit=*os->length;
    }else{
        source=vol->find(name);
        if(isDisk(source)){
            limit=source>=fdFirst?143360UL:(u32)diskBlocks[source-32770u]*512;
            if(source==32772u && limit==512){
                /* Unbridged machine, query the ProDOS volume header. */
                if(!diskPage(2)||page[4]<0xf1||page[35]!=39||page[36]!=13)return 0;
                limit=(*(u16*)(page+41))*512UL;
            }
            return limit!=0;
        }
        if(!source || (vol->mode(source)&0170000)!=REGULAR)return 0;
        limit=vol->size(source);
    }
    return 1;
}

static int readInput(void *dest,u16 count){
    u16 n,done=0,offset;
    u8 *p=dest;
    while(done<count && position<limit){
        if(!available){
            indexIn=0;
            n=limit-position>512?512:(u16)(limit-position);
            if(isDisk(source)){
                indexIn=(u16)position&511;
                if(n>512-indexIn)n=512-indexIn;
                if(!diskPage((u16)(position>>9)))return -1;
            }else if(source){
                if(vol->read(source,position,page,n)!=n)return -1;
            }else if(limit<=768 || position<256){
                if(limit>768 && n>256-position)n=256-position;
                memcpy(page,*os->input+(u16)position,n);
            }else{
                offset=(u16)position-256;
                indexIn=offset&511;
                if(n>512-indexIn)n=512-indexIn;
                if(!os->block(1,*os->swapBase+(*os->input==(u8*)0xa00?64:159)
                   +(offset>>9),page))return -1;
            }
            available=n;
        }
        n=count-done;
        if(n>available)n=available;
        memcpy(p+done,page+indexIn,n);
        indexIn+=n;
        available-=n;
        done+=n;
        position+=n;
    }
    return done;
}
