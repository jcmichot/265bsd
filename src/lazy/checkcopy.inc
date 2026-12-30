/* The shell dispatches plain cp to /lib/pcopy. Resolve the leaf before
 * trying ProDOS or creating a local destination. */
static char newpath[48];
static u8 copyFail(const char *msg){
    outs("cp: ");puts80(msg);return 0;
}
static u8 copyFile(char *name,u8 move){
    char *to=strchr(name,' '), *leaf;
    u16 from,dest,n;
    u32 pos=0,size;
    void *buf=(void*)0xac00;
    (void)move;
    if(!to)return copyFail("usage: cp source destination");
    *to++=0;
    while(*to==' ')to++;
    if(!*to)return copyFail("missing destination");
    REG(0x1e81)=0;
    from=fs->find(name);
    if(!from && REG(0x1e81))return 0;
    if(!from || (fs->mode(from)&0170000)!=REGULAR)return copyFail("cannot open source");
    size=fs->size(from);
    dest=fs->find(to);
    if(dest && (fs->mode(dest)&DIR)){
        leaf=strrchr(name,'/');
        leaf=leaf?leaf+1:name;
        if(strlen(leaf)>14)return copyFail("use a shorter destination name (14 bytes on V7)");
        if(strlen(to)+strlen(leaf)+2>sizeof newpath)return copyFail("destination path too long");
        strcpy(newpath,to);
        if(to[strlen(to)-1]!='/')strcat(newpath,"/");
        strcat(newpath,leaf);
        to=newpath;
        dest=fs->find(to);
    }
    if(dest)return copyFail("destination exists");
    if(proTarget(to))return proSave(to,0,0,from);
    dest=fs->create(to,0);
    if(!dest)return copyFail("cannot create destination");
    while(pos<size){
        n=fs->read(from,pos,buf,from<0x4000 && pos!=66560UL?5120:4096);
        if(!n || fs->write(dest,pos,buf,n)!=n){
            fs->unlink(to,0);
            return copyFail(n?"write failed (check free space)":"source read failed");
        }
        pos+=n;
    }
    return 1;
}
