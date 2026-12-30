/* Page arenas for exclusive foreground X80 clients. Use only the
 * compiler windows: 16 sectors per bank. AUX0 and task images are
 * never touched. Each arena owns a separate, dense V7 suffix.
 * A frame is assigned on the first write, never on a read miss.
 * The caller supplies one directory byte per RAM frame (at most 240). */
typedef struct {
    char *path;
    u8 *frame;
    u16 ino;
    u16 pages,limit;
    u8 ram;
} Store65;
static u8 nextFrame,endFrame;
static void farinit(u8 first){
    u8 banks=*os->banks;
    nextFrame=(first-1)*16;
    endFrame=banks>15?240:(banks-1)*16;
}
static void faropen(Store65 *s,char *path,u8 *map,u16 limit){
    s->path=path;s->frame=map;s->limit=limit;
    s->pages=s->ram=0;s->ino=0;
}
static void close65(Store65 *s){
    if(s->ino)vol->unlink(s->path,0);
    s->ino=0;
}
static void faralloc(Store65 *s){
    if(s->pages>=s->limit)PAGE_ERROR("arena full");
    if(nextFrame<endFrame){
        s->frame[s->ram++]=nextFrame++;
    }else if(!s->ino){
        if(vol->find(s->path))PAGE_ERROR("scratch unavailable");
        s->ino=vol->create(s->path,0);
        if(!s->ino)PAGE_ERROR("scratch create");
    }
    s->pages++;
}
static void page65(Store65 *s,u8 op,u16 number,void *buf){
    u8 frame,bank;
    u32 pos;
    if(number>=s->pages){
        if(number!=s->pages||op!=2)PAGE_ERROR("unallocated page");
        faralloc(s);
    }
    if(number<s->ram){
        frame=s->frame[number];
        bank=1+(frame>>4);
        os->aux(op,os->monitor->bankmap[bank],
                (frame<64?0x40:0xa0)+2*(frame&15),buf);
        return;
    }
    pos=(u32)(number-s->ram)<<9;
    if((op==1?vol->read(s->ino,pos,buf,512):
              vol->write(s->ino,pos,buf,512))!=512)PAGE_ERROR("scratch I/O");
}
