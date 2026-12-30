/* tmpfs and ramfs share V7 path lookup and directory operations. */
#define VOL 16384
#define DEVROOT 32768u
u16 modeNode(u16 i) {
    u16 mode;
    if(isDisk(i))return 0400;
    if(i>=DEVROOT)return REGULAR|0600;
    i=decodeVolume(i);
    mode=fmode(i);
    if(second&&MKIND[MSLOT]!=3)mode&=~0222;
    second=0;
    return mode;
}
u32 nodeSize(u16 i) {
    u32 n;
    if(i>=DEVROOT)return 0;
    i=decodeVolume(i);
    n=fsize(i);
    second=0;
    return n;
}
u16 nodeRead(u16 i,u32 off,void *p,u16 n) {
    if(i>=DEVROOT)return 0;
    i=decodeVolume(i);
    n=readfile(i,off,p,n);
    second=0;
    return n;
}
static u16 nodeWrite(u16 i,u32 off,void *p,u16 n) {
    u16 k,save;
    if(beginWrite(i))return finishWrite(writefile(LOCALINO(i),off,p,n));
    if(i==DEVROOT+1)return n;
    if(i!=DEVROOT+2)return 0;
    save=output;output=0;
    for(k=0;k<n;k++)emit(((u8*)p)[k]);
    output=save;
    return n;
}
static u8 clearNode(u16 i) {
    if(beginWrite(i))return finishWrite(accessLocal(LOCALINO(i),2)&&truncate(LOCALINO(i)));
    return i==DEVROOT+1||i==DEVROOT+2;
}
static void listNode(u16 i) { (void)i; }
static const Filesystem v7={mount,lookup,create,unlinkfile,nodeSize,modeNode,nodeRead,nodeWrite,clearNode,listNode};
