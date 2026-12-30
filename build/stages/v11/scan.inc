/* Contrôle indépendant du cache. Carte de 65536 bits dans l'espace
 * libre derrière le programme appel. La passe des blocs reste en lecture seule. */
#define MAP ((u8*)0xa000)
#define BLOCK ((u8*)0x9e00)
#define INODES ((u8*)0x9c00)
#define INDEX ((u8*)0x9a00)
#define U16(p) (*(u16*)(p))
static u16 missing[12];
static u8 recover,total;
static u16 limit,claimed;
static u8 claim(u16 b) {
    u8 mask=1<<(b&7);
    if(b<1026||b>=limit||(MAP[b>>3]&mask))return 0;
    MAP[b>>3]|=mask;
    claimed++;
    return 1;
}
/* Recovery is conservative. A reference past EOF needs the offline
 * checker, which can truncate the uncommitted suffix on a copy. */
static u8 safeTail(u8 *p,u16 i){
    if(recover)for(;i<128;i++)if(U16(p+2+4*i))return 0;
    return 1;
}
static u8 leaves(u16 block,u16 count) {
    u16 i;
    if(!claim(block)||!io(1,block,BLOCK))return 0;
    for(i=0;i<count;i++)if(!claim(U16(BLOCK+2+i*4)))return 0;
    return safeTail(BLOCK,i);
}
/* Chaque niveau a son tampon afin que le fils ne detruise pas
 * le bloc d'index de son parent. */
#define TOP ((u8*)0x9800)
static u8 level2(u16 b,u16 count){
    u16 i;
    if(!claim(b)||!io(1,b,INDEX))return 0;
    for(i=0;count;i++){
        if(!leaves(U16(INDEX+2+i*4),count>128?128:count))return 0;
        count=count>128?count-128:0;
    }
    return safeTail(INDEX,i);
}
static u8 scanNode(u8 *p){
    u32 size=((u32)U16(p+8)<<16)|U16(p+10);
    u16 n,i,b;
    if(size>33326080UL)return 0;
    n=(size+511)>>9;
    for(i=0;i<n&&i<10;i++)if(!claim(U16(p+13+i*3)))return 0;
    if(recover&&((U16(p)&0170000)==0100000||(U16(p)&0170000)==DIR)){
        for(;i<10;i++)if(U16(p+13+i*3))return 0;
        if((n<=10&&U16(p+43))||(n<=138&&U16(p+46))||
           (n<=16522&&U16(p+49)))return 0;
    }
    if(n<=10)return 1;
    n-=10;
    if(!leaves(U16(p+43),n>128?128:n))return 0;
    if(n<=128)return 1;
    n-=128;
    if(!level2(U16(p+46),n>16384?16384:n))return 0;
    if(n<=16384)return 1;
    n-=16384;
    b=U16(p+49);
    if(!claim(b)||!io(1,b,TOP))return 0;
    for(i=0;n;i++){
        if(!level2(U16(TOP+2+i*4),n>16384?16384:n))return 0;
        n=n>16384?n-16384:0;
    }
    return safeTail(TOP,i);
}
static u8 checkVolume(void) {
    u16 freeCount,unused,i,j,b,n;
    u8 *p;
    memset(MAP,0,8192);
    claimed=0;
    if(!io(1,1,BLOCK))return 0;
    limit=U16(BLOCK+4);
    if(limit!=*os->swapBase-OVL_SIZE*OVL_COUNT-EXTRA_BLOCKS-XBLOCKS || limit<=1078)return 0;
    freeCount=U16(BLOCK+420);
    unused=U16(BLOCK+422);
    p=BLOCK+6;
    for(;;) {
        n=U16(p);
        if(!n||n>50)return 0;
        for(i=1;i<n;i++)if(!claim(U16(p+4+i*4)))return 0;
        b=U16(p+4);
        if(!b)break;
        if(!claim(b)||!io(1,b,BLOCK))return 0;
        p=BLOCK;
    }
    if(claimed!=freeCount)return 0;
    for(i=2;i<1026;i++) {
        if(!io(1,i,INODES))return 0;
        for(j=0;j<512;j+=64) {
            if(!U16(INODES+j))unused--;
            else if(!scanNode(INODES+j))return 0;
        }
    }
    if(unused)return 0;
    if(claimed==limit-1026)return 1;
    if(!recover||limit-1026-claimed>12)return 0;
    /* Collect before checkNames reuses MAP. Never recycle system blocks. */
    for(b=1026;b<limit;b++){
        if(MAP[b>>3]==255){b|=7;continue;}
        if(!(MAP[b>>3]&(1<<(b&7)))){
            if(b<1078||total>=12)return 0;
            missing[total++]=b;
        }
    }
    return total==limit-1026-claimed;
}

/* Once the allocation audit succeeds, reuse its bitmap for inode sets.
 * Never reconnect a file referenced by a disconnected directory. */
#define USED MAP
#define DIRSET (MAP+1024)
#define NAMED (MAP+2048)
#define REACHED (MAP+3072)
#define VISITED (MAP+4096)
static u8 contains(u8 *set,u16 ino){
    --ino;
    return set[ino>>3]&(1<<(ino&7));
}
static void mark(u8 *set,u16 ino){
    --ino;
    set[ino>>3]|=1<<(ino&7);
}
static u8 entry[16],nodeBuf[64];
static u8 visit(u16 dir){
    u32 pos,size=vol->size(dir);
    u16 ino;
    if(size<32 || (size&15))return 0;
    for(pos=0;pos<size;pos+=16){
        if(vol->read(dir,pos,entry,16)!=16)return 0;
        ino=U16(entry);
        if(!ino)continue;
        if(ino>8192||!contains(USED,ino))return 0;
        if(entry[2]=='.'&&(!entry[3]||(entry[3]=='.'&&!entry[4])))continue;
        mark(NAMED,ino);
        if(contains(REACHED,dir))mark(REACHED,ino);
    }
    return 1;
}
static u8 reconnect(u16 dir,u16 ino){
    char path[27];
    u32 end;
    strcpy(path,"/lost+found/#");
    utoa(ino,path+13,10);
    if(vol->find(path)||!os->getinode(ino,nodeBuf,0))return 0;
    if((U16(nodeBuf)&0170000)!=REGULAR)return 0;
    memset(entry,0,16);
    U16(entry)=ino;
    strcpy((char*)entry+2,path+12);
    end=vol->size(dir);
    if(vol->write(dir,end,entry,16)!=16)return 0;
    if(U16(nodeBuf+2)!=1){
        U16(nodeBuf+2)=1;
        if(!os->getinode(ino,nodeBuf,1))return 0;
    }
    outs("recovered ");puts80(path);
    return 1;
}
static u8 checkNames(u8 repair){
    u16 block,off,i=1,lost;
    u8 progress,clean=1;
    memset(MAP,0,5120);
    for(block=2;block<1026;block++){
        if(!io(1,block,INODES))return 0;
        for(off=0;off<512;off+=64,i++){
            if(!U16(INODES+off))continue;
            mark(USED,i);
            if((U16(INODES+off)&0170000)==DIR)mark(DIRSET,i);
        }
    }
    if(!contains(DIRSET,2))return 0;
    mark(REACHED,2);
    do{
        progress=0;
        for(i=2;i<=8192;i++)if(contains(DIRSET,i)&&contains(REACHED,i)&&!contains(VISITED,i)){
            if(!visit(i))return 0;
            mark(VISITED,i);
            progress=1;
        }
    }while(progress);
    /* A missing parent requires an offline namespace repair. Do not
     * attach its children a second time or rewrite '..' speculatively. */
    for(i=2;i<=8192;i++)if(contains(DIRSET,i)&&!contains(VISITED,i)){
        outs("orphan directory ");number(i);emit(10);return 0;
    }
    lost=vol->find("/lost+found");
    if(repair&&!lost)lost=vol->create("/lost+found",1);
    if(repair&&(!lost||lost<=2||lost>8192||(vol->mode(lost)&0170000)!=DIR))return 0;
    for(i=3;i<=8192;i++)if(contains(USED,i)&&!contains(NAMED,i)){
        outs("orphan inode ");number(i);emit(10);
        if(!repair)clean=0;
        else if(!reconnect(lost,i))return 0;
    }
    return clean;
}

/* Explicit recovery only. Publish the chain last, after namespace checks.
 * These addresses are specific to the pinned hybrid kernel. */
#define LIVE ((u8*)0xf6e3)
static u8 reclaim(void){
    u16 count,b;
    if(!io(1,1,BLOCK)||memcmp(BLOCK+6,LIVE+6,202)||
       U16(BLOCK+420)!=U16(LIVE+420))return 0;
    count=U16(BLOCK+6);
    while(total){
        b=missing[--total];
        if(count==50){
            memset(INDEX,0,512);
            memcpy(INDEX,BLOCK+6,202);
            if(!io(2,b,INDEX))return 0;
            count=0;
        }
        U16(BLOCK+8+4*count)=0;
        U16(BLOCK+10+4*count)=b;
        U16(BLOCK+6)=++count;
        U16(BLOCK+420)++;
    }
    if(!io(2,1,BLOCK))return 0;
    memcpy(LIVE+6,BLOCK+6,202);
    U16(LIVE+420)=U16(BLOCK+420);
    memset((void*)0xd8eb,0,256);
    U16(0xf8e3)=0;
    return 1;
}
