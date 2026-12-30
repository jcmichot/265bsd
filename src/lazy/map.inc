/* Cache individual objects. Directory enumeration does not allocate inodes. */
#undef RECORD
#define RECORD ((struct Record*)0xb600)
/* Each handle is type, references, encoded inode and byte offset.
 * The installer checks the address against the kernel handle allocator. */
static u8 pinned(u8 id) {
    u16 ino=0x4000 | ((u16)MSLOT<<10) | id;
    u8 *p;
    if (cwd==ino || id==REG(0x6572)) return 1;
    for (p=(u8*)0xf3cb+24; p<(u8*)0xf4cb; p+=8)
        if (p[1] && U16(p+2)==ino) return 1;
    return 0;
}
#include "ranges.inc"
static u32 modified;
#include "filetime.inc"
u8 client(void) {
    u8 id, first, last, key, page, attempts;
    u8 dir=REG(0x69fc);
    u32 len=SIZE32(0x69f8);
    REG(0x69ff)=0;
    if (!transfer(1,139,INFO)) return 0;
    first=dir?3:15;
    last=dir?14:30;
    key=dir?0:1;
    id=INFO->owner[key]+1;
    if (id<first || id>last) id=first;
    attempts=last-first+1;
    while (pinned(id)) {
        if (!--attempts) return 0;
        if (++id>last) id=first;
    }
    INFO->owner[key]=id;
    page=(id-1)>>3;
    if (!transfer(1,page,NODEPAGE)) return 0;
    node=NODEPAGE+64*((id-1)&7);
    memset(node,0,64);
    if (dir) {
        U16(node)=040555;
        U16(node+2)=2;
        U16(node+10)=65520u;
        node[14]=id+6;
    } else {
        if (!fileNode(id,len)) return 0;
    }
    /* V7 stores 32-bit times as high word followed by low word. */
    if(INFO->kind==5)filetime((u8*)0x6a00);
    else {
        u8 i;
        modified=0;
        for(i=0;i<4;i++)modified=(modified<<8)|REG(0x6a00+i);
    }
    U16(node+56)=modified>>16;
    U16(node+58)=modified;
    RECORD->parent=REG(0x6572);
    RECORD->dir=dir;
    RECORD->size=len;
    strcpy(RECORD->path,(char*)0x6900);
    if (transfer(2,id==30 ? 4 : 2+id,RECORD) && transfer(2,page,NODEPAGE) && transfer(2,139,INFO))
    {
        u8 tag=REG(0x69fd);
        if (tag>=16 && tag<42 && (tag>>1)!=id+6)
            REG(0x68e0+MSLOT)=tag;
        REG(0x69ff)=id;
    }
    return 0;
}
