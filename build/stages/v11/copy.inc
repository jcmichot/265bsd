/* cp owns its X80 window. A full non-final 64 KiB network band may use
 * private compiler frames after the first 4 KiB. No disk-backed far spill.
 * The last band always retains normal VFS cache semantics. */
#include "fastalloc.h"
#define PAGE_ERROR(msg) return

#define REQUEST REG(0x68b3)
#define ANSWER  REG(0x68b4)
#define OWNER   REG(0x68b5)
void __fastcall__ readBand(u16 bankPage);
static u8 extended, cachedPages, driveId, budget;
static void forgetBand(void){
    if(cachedPages)REG(0x68e0+driveId)=0;
    cachedPages=0;
}
static void setupBand(u16 ino,u32 size){
    u8 kind;
    extended=0;
    budget=0;
    cachedPages=0;
    if(ino<0x4000 || ino>=0x8000 || size<=65536UL ||
       *os->loan || REG(0x68fb) || os->busy())return;
    driveId=MSERIAL(ino);
    kind=MKIND[driveId];
    if(kind!=5 && kind!=6)return;
    /* The reader always uses contiguous frames starting at bank 1.
     * Reserve only complete windows, without building a 128-byte map. */
    budget=*os->banks>=9?128:1;
}
static u16 nextChunk(u16 ino,u32 pos,u8 *buf,u32 left){
    u8 i, frame, bank, page;
    u16 n;
    /* Amortize alternating source/destination inode lookups over ten
     * sectors for local copies. VFS windows stay aligned to 4 KiB. */
    /* Stop at the first double-indirect leaf before resuming 10-sector batches. */
    if(!budget)return fs->read(ino,pos,buf,ino<0x4000 && pos!=66560UL?5120:4096);
    /* When 120 sectors are in AUX, the reader can reuse those disk
     * slots for the end of the same stream. Never expose a second VFS
     * tag. The range is valid only for this copy and this mount. */
    if(extended && (u16)(pos>>16)&1){
        u16 offset=0, bytes=left>4096?4096:(u16)left;
        u16 sector=MBASE[driveId]+216+((u16)pos>>9);
        if(left>61440UL)return 0;
        while(offset<bytes){
            if(!io(1,budget==1?MBASE[driveId]+((offset+((u16)pos))>>9)+
                ((offset+(u16)pos)<6656?19:191):sector,buf+offset))return 0;
            sector++;offset+=512;
        }
        return bytes;
    }
    if(!(u16)pos){
        forgetBand();
        if(left>65536UL){
            OWNER=driveId;
            ANSWER=0;
            REQUEST=budget;
            n=fs->read(ino,pos,buf,4096);
            REQUEST=0;
            extended=ANSWER==129;
            cachedPages=extended?budget:ANSWER;
            ANSWER=0;
            return n;
        }
    }
    frame=(u16)pos>>9;
    if(cachedPages && frame>=8 && frame+8<=cachedPages && !(pos&4095)){
        /* Each 4 KiB group belongs to one physical bank. Resolve the
         * bank once for all eight page pairs, never touching AUX0. */
        bank=os->monitor->bankmap[1+(frame>>4)];
        page=(frame<64?0x40:0xa0)+2*(frame&15);
        readBand(((u16)bank<<8)|page);
        return 4096;
    }
    return fs->read(ino,pos,buf,4096);
}
/* cp crée une nouvelle destination. mv utilise un lien V7. */
static u8 copyFile(char *name,u8 move) {
    char *to=strchr(name,' ');
    u16 from,dest,n;
    u32 pos=0,size;
    void *buf;
    if(!to)return 0;
    *to++=0;
    from=fs->find(name);
    if(!from||!(fs->mode(from)&REGULAR)||fs->find(to))return 0;
#ifdef CMD_cp
    if(proTarget(to))return proSave(to,0,0,from);
#endif
    if(move) {
        if(!linkfile(name,to))return 0;
        if(fs->unlink(name,0))return 1;
        fs->unlink(to,0);
        return 0;
    }
    buf=(void*)0xac00; /* link map checked by make.py */
    if(!buf)return 0;
    dest=fs->create(to,0);
    if(!dest)return 0;
    size=fs->size(from);
    setupBand(from,size);
    while(pos<size) {
        n=nextChunk(from,pos,buf,size-pos);
        if(!n||fs->write(dest,pos,buf,n)!=n) {
            forgetBand(); fs->unlink(to,0);return 0;
        }
        pos+=n;
    }
    forgetBand();
    return 1;
}
