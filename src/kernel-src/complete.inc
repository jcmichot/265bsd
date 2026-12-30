/* Le module d'édition est seul dans $8600..$99ff. Le tampon de
 * recherche au-dessus de $a000 ne survit pas à une autre commande. */
#define TOKEN ((char*)0xa000)
#define COMMON ((char*)0xa100)
#define REC ((u8*)0xa120)
#define matchCount REG(0xa140)
#define commonLen REG(0xa141)
#define prefixLen REG(0xa142)
#define isDir REG(0xa143)
#define prefix (*(char**)0xa144)
static void offer(char *s,u8 dir){
    u8 i;
    if(!*s||(!prefixLen&&*s=='.')||strncmp(s,prefix,prefixLen))return;
    if(!matchCount){
        strcpy(COMMON,s);commonLen=strlen(s);isDir=dir;
    }else{
        for(i=0;i<commonLen&&s[i]==COMMON[i];i++);
        COMMON[i]=0;commonLen=i;
    }
    if(matchCount<255)matchCount++;
}
static void scanNames(const char *path,u8 commands){
    u16 ino=fs->find(path),i,mode;
    u32 off;
    char *name=(char*)REC+2;
    if(!ino||!(fs->mode(ino)&DIR))return;
    for(off=0;off<65536UL;off+=16){
        if(fs->read(ino,off,REC,16)!=16)break;
        i=*(u16*)REC;
        if(!i)continue;
        REC[16]=0;
        if(strncmp(name,prefix,prefixLen))continue;
        mode=fs->mode(i+(ino>16384?16384:0));
        if(!commands||(mode&0111))offer(name,(mode&DIR)!=0);
    }
    if(ino==devDir){
        strcpy(name,"hd1");
        for(i=1;i<=9;i++){name[2]='0'+i;if(diskBlocks[i])offer(name,0);}
        offer("console",0);offer("null",0);
        strcpy(name,"fds1d1");
        for(i=0;i<14;i++)if(fdMask&(2<<(i/2))){
            name[3]='1'+i/2;name[5]='1'+(i&1);offer(name,0);
        }
    }
}
static u8 complete(u8 at,u8 n){
    u8 start=at,extra,slash;
    char *p;
    while(start&&!strchr(" |;&<>",line[start-1]))start--;
    memcpy(TOKEN,line+start,at-start);TOKEN[at-start]=0;
    p=strrchr(TOKEN,'/');prefix=p?p+1:TOKEN;
    prefixLen=strlen(prefix);matchCount=commonLen=0;
    if(p){*p=0;scanNames(p==TOKEN?"/":TOKEN,0);}
    else if(!start||strchr("|;&",line[start-1])){
        /* Scan the same PATH as the loader without modifying vars. */
        char dirs[48],*dir=dirs,*end;
        strcpy(dirs,vars[23]+5);
        while(*dir){
            end=strchr(dir,':');
            if(end)*end=0;
            scanNames(*dir?dir:".",1);
            if(!end)break;
            dir=end+1;
        }
        offer("cd",0);offer("history",0);offer("exit",0);
    }else scanNames(".",0);
    if(!matchCount)return at;
    extra=commonLen-prefixLen;
    slash=matchCount==1&&at==n;
    if(n+extra+slash>155)return at;
    memmove(line+at+extra+slash,line+at,n-at+1);
    memcpy(line+at,COMMON+prefixLen,extra);
    at+=extra;
    if(slash)line[at++]=isDir?'/':' ';
    return at;
}
