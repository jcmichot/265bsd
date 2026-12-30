/* Keep the manifest on V7, independent of auxiliary RAM and file count. */
static struct {
    char path[76];
    u32 length,stamp;
    u16 mode;
} item;
static u16 manifest, inodeWords[32];
static u32 total;
static char *base,localPath[80];
static char scratch[]="/.rs65-list";
static u8 session(char *module);
static u8 exchange(u8 *ip,u16 port,char *module)
{
    u8 ok;
    rs_failed=framed=rs_pos=used=remaining=0;
    ok=connect4(ip,port);
    if(ok){
        puts80("TCP connected");
        ok=session(module);
    }
    command(16);
    return ok;
}
/* Reject names that would alias, truncate or escape the local tree. */
static u8 remember(u32 length,u32 stamp,u16 mode)
{
    char *p=rs_name;
    u8 n=0;
    if(strlen(p)>=sizeof(item.path) || strlen(p)+strlen(base)+2>80) return 0;
    if(strcmp(p,".")){
        if(strstr(p,"..") || strstr(p,".rs65-")) return 0;
        for(;*p;p++){
            if(*p=='/'){
                if(!n || (n==1 && p[-1]=='.')) return 0;
                n=0;
            }else if(!strchr("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.-",*p) || ++n>14) return 0;
        }
        if(!n || (n==1 && p[-1]=='.')) return 0;
    }else if(!(mode&DIR)) return 0;
    strcpy(item.path,rs_name);
    item.length=length; item.stamp=stamp; item.mode=mode;
    if(vol->write(manifest,total*sizeof(item),&item,sizeof(item))!=sizeof(item)) return 0;
    total++;
    return 1;
}
static u8 readNode(u16 ino)
{
    return ino && ino<=8192 && os->getinode(ino,(u8*)inodeWords,0);
}
static u32 modified(void)
{
    return ((u32)inodeWords[28]<<16)|inodeWords[29];
}
static u8 attributes65(u16 ino)
{
    if(!readNode(ino)) return 0;
    if(modified()==item.stamp && !((inodeWords[0]^item.mode)&0777)) return 1;
    if(os->ids[*os->suDepth].uid && os->ids[*os->suDepth].uid!=inodeWords[2]) return 0;
    inodeWords[0]=(inodeWords[0]&~0777)|(item.mode&0777);
    inodeWords[28]=item.stamp>>16;
    inodeWords[29]=item.stamp;
    return os->getinode(ino,(u8*)inodeWords,1);
}
/* Protocol 29 lists parents before their children. Restore directory
 * timestamps in reverse order after all links have been installed. */
static u8 tree(u8 *ip,u16 port,char *module)
{
    u32 index,changed=0,skipped=0;
    u16 ino;
    u8 pass;
    if(!exchange(ip,port,module) || !total) return 0;
    for(pass=0;pass<2;pass++){
        for(index=0;index<total;index++){
            u32 row=pass?total-1-index:index;
            if(vol->read(manifest,row*sizeof(item),&item,sizeof(item))!=sizeof(item)) return 0;
            strcpy(localPath,base);
            if(strcmp(item.path,".")){
                strcat(localPath,"/");
                strcat(localPath,item.path);
            }
            ino=vol->find(localPath);
            if((item.mode&0170000u)==DIR){
                if(!ino && !pass) ino=vol->create(localPath,1);
                if(!readNode(ino) || !(inodeWords[0]&DIR)) return 0;
                if(pass && !attributes65(ino)) return 0;
                continue;
            }
            if(pass) continue;
            if((item.mode&0170000u)!=REGULAR) return 0;
            if(ino && (!readNode(ino) || (inodeWords[0]&0170000u)!=REGULAR)) return 0;
            if(ino && modified()==item.stamp && vol->size(ino)==item.length) { skipped++; if(verbose>1){outs("skip ");puts80(localPath);} }
            else {
                target=localPath;
                remote=item.path;
                if(!exchange(ip,port,module)) return 0;
                changed++;
                ino=vol->find(localPath);
            }
            if(!attributes65(ino)) return 0;
        }
    }
    dec80(changed,1);outs(" transferred, ");dec80(skipped,1);puts80(" skipped");
    return 1;
}
