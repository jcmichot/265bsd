/* cp crée une nouvelle destination. mv utilise un lien V7. */
static u8 copyFile(char *name,u8 move) {
    char *to=strchr(name,' ');
    u16 from,dest,n;
    u32 pos=0,size;
    void *buf=(void*)0xb000;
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
    dest=fs->create(to,0);
    if(!dest)return 0;
    size=fs->size(from);
    while(pos<size) {
        n=fs->read(from,pos,buf,512);
        if(!n||fs->write(dest,pos,buf,n)!=n) {
            fs->unlink(to,0);return 0;
        }
        pos+=n;
    }
    return 1;
}
