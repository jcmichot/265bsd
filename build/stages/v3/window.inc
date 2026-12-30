/* cp owns its X80 window. A full non-final 64 KiB network band may use
 * private compiler frames after the first 4 KiB. No disk-backed far spill.
 * The last band always retains normal VFS cache semantics. */
#include "fastalloc.h"
#define PAGE_ERROR(msg) return
#include "faralloc.h"
#define REQUEST REG(0x68b3)
#define ANSWER  REG(0x68b4)
#define OWNER   REG(0x68b5)
static u8 frames[128], cachedPages, driveId, budget;
static Store65 arena;
static void forgetBand(void){
    if(cachedPages)REG(0x68e0+driveId)=0;
    cachedPages=0;
}
static void setupBand(u16 ino,u32 size){
    u8 kind;
    budget=0;
    cachedPages=0;
    if(ino<0x4000 || ino>=0x8000 || size<=65536UL ||
       *os->banks<7 || *os->loan || REG(0x68fb) || os->busy())return;
    driveId=MSERIAL(ino);
    kind=MKIND[driveId];
    if(kind!=5 && kind!=6)return;
    farinit(1);
    faropen(&arena,0,frames,128);
    budget=endFrame<128?endFrame:128;
    while(arena.pages<budget)faralloc(&arena);
}
static u16 nextChunk(u16 ino,u32 pos,u8 *buf,u32 left){
    u8 i, frame;
    u16 n;
    if(!budget)return fs->read(ino,pos,buf,4096);
    if(!(u16)pos){
        forgetBand();
        if(left>65536UL){
            OWNER=driveId;
            ANSWER=0;
            REQUEST=budget;
            n=fs->read(ino,pos,buf,4096);
            REQUEST=0;
            cachedPages=ANSWER;
            ANSWER=0;
            return n;
        }
    }
    frame=(u16)pos>>9;
    if(cachedPages && frame>=8 && frame+8<=cachedPages && !(pos&4095)){
        for(i=0;i<8;i++){
            page65(&arena,1,frame+i,buf);
            buf+=512;
        }
        return 4096;
    }
    return fs->read(ino,pos,buf,4096);
}
