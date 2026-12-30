/* A_CALL editors cannot invoke a process BRK. Reserve 8 KiB extents
 * through the same AUX0 owner map as xmalloc. No yield while updating
 * the directory. 254 is outside the process handle range (1..63). */
#define LIMIT 65536UL
#define STAGE ((char*)0x7300)
#define DIRECTORY ((u8*)0x7300)
#define OWNER (DIRECTORY+256)
#define CACHE ((char*)0xb800)
#define SLOTS 4
#define CACHEPTR(i) (CACHE+((u16)(i)<<9))
#define EDITOR 254
static u8 extents[16],ram,first,slots[SLOTS],modified[SLOTS],victim;
static u8 current[16],saved[16],initialized[32];
static u32 gap,oldgap;
static u8 fault,wasDirty;

static void releasePages(void){
    u8 i;
    api->aux(1,0,0x80,DIRECTORY);
    for(i=0;i<16;i++)if(OWNER[extents[i]]==EDITOR)OWNER[extents[i]]=0;
    api->aux(2,0,0x80,DIRECTORY);
}
static u8 reservePages(void){
    u8 i,n=0,b=*api->banks;
    first=b==64?30:16;
    ram=b<4?0:b==4?1:2;
    if(b>first)ram+=b-first;
    api->aux(1,0,0x80,DIRECTORY);
    for(i=0;i<ram+XBLOCKS/16 && n<16;i++){
        if(OWNER[i])continue;
        OWNER[i]=EDITOR;
        extents[n++]=i;
    }
    if(n!=16)return 0;
    api->aux(2,0,0x80,DIRECTORY);
    memset(slots,255,sizeof(slots));
    return 1;
}
static void pageIO(u8 op,u8 index,char *buf){
    u8 e=extents[index>>4],p=index&15,b;
    if(e<ram){
        b=e<2?3+e:first+e-2;
        api->aux(op,api->monitor->bankmap[b],(e<2?0x20:0xa0)+2*p,buf);
    }else if(!api->block(op,*api->swapBase-INDEXSTART-XBLOCKS+16u*(e-ram)+p,buf))
        fault=1;
}
static u8 mask(u8 i){return 1<<(i&7);}
static u8 physical(u8 p){return current[p>>3]&mask(p)?p+128:p;}
static void spill(u8 i){
    u8 index;
    if(!modified[i]||fault)return;
    index=physical(slots[i]);
    pageIO(2,index,CACHEPTR(i));
    initialized[index>>3]|=mask(index);
    modified[i]=0;
}
/* Each logical page has two possible backing pages. Switch to its
 * other half on the first write after a snapshot. */
static char *page(u8 p,u8 write){
    u8 i,index,m;
    for(i=0;i<SLOTS;i++)if(slots[i]==p)break;
    if(i==SLOTS){
        i=victim++&(SLOTS-1);
        spill(i);
        slots[i]=p;
        index=physical(p);
        if(initialized[index>>3]&mask(index))pageIO(1,index,CACHEPTR(i));
        else memset(CACHEPTR(i),0,512);
    }
    if(write){
        m=mask(p);
        if(canundo&&!((current[p>>3]^saved[p>>3])&m))current[p>>3]^=m;
        modified[i]=1;
    }
    return CACHEPTR(i);
}
static void snapshot(void){
    u8 i;
    for(i=0;i<SLOTS;i++)spill(i);
    memcpy(saved,current,16);
    oldcur=cur;oldlen=len;oldgap=gap;wasDirty=dirty;canundo=1;
}
static void undo(void){
    if(!canundo)return;
    memset(slots,255,sizeof(slots));
    memset(modified,0,sizeof(modified));
    memcpy(current,saved,16);
    cur=oldcur;len=oldlen;gap=oldgap;dirty=wasDirty;canundo=0;
}
/* A gap splits the text at 'gap'. The suffix is right aligned at
 * 65536. Only physical byte addresses are narrowed to 16 bits. */
static u16 physicalOffset(u32 p){return p<gap?(u16)p:(u16)(p-len);}
static char *pointer(u16 offset,u8 write){
    return page(offset>>9,write)+(offset&511);
}
static char get(u32 p){return *pointer(physicalOffset(p),0);}
static void change(u32 p,char c){
    *pointer(physicalOffset(p),1)=c;dirty=1;
}
static u16 span(u32 p){
    u32 n=(p<gap?gap:len)-p;
    u16 room=512-(physicalOffset(p)&511);
    return n<room?(u16)n:room;
}
static void readText(u32 p,char *dst,u16 n){
    u16 k;
    while(n){
        k=span(p);if(k>n)k=n;
        memcpy(dst,pointer(physicalOffset(p),0),k);
        n-=k;dst+=k;p+=k;
    }
}
static void writeBytes(u16 at,char *src,u16 n){
    u16 k;
    while(n){
        k=512-(at&511);if(k>n)k=n;
        memcpy(pointer(at,1),src,k);
        at+=k;src+=k;n-=k;
    }
}
static void moveGap(u32 p){
    u32 distance;
    u16 n;
    if(len==LIMIT)gap=p;
    while(gap!=p&&!fault){
        distance=gap<p?p-gap:gap-p;
        n=distance>512?512:(u16)distance;
        if(gap<p){
            readText(gap,STAGE,n);
            writeBytes((u16)gap,STAGE,n);
            gap+=n;
        }else{
            readText(gap-n,STAGE,n);
            gap-=n;
            writeBytes((u16)(gap-len),STAGE,n);
        }
    }
}
static void erase(u32 p,u32 n){
    if(!n||p>len||n>len-p)return;
    moveGap(p);
    len-=n;cur=p;dirty=1;
}
static void add(char *s,u16 n){
    if(n>LIMIT-len){msg="BUFFER FULL";return;}
    moveGap(cur);
    writeBytes((u16)gap,s,n);
    gap+=n;len+=n;cur+=n;dirty=1;
}
