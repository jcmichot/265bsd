/* Sequentially allocated pages. The link editor keeps banks 1 and 2
 * for output. Use the same safe windows as PCC in banks 3 through 15.
 * The file contains only the suffix, with no holes on V7. */
typedef struct { char *path; u16 ino; u8 first,ram; } Store65;
static Store65 table65;
static void open65(Store65 *s,char *path,u8 first,u8 end){
    u8 banks=*os->banks;
    s->path=path;
    s->first=first;
    if(banks>end)banks=end;
    s->ram=banks>first?(banks-first)*16:0;
}
static void close65(Store65 *s){
    if(s->ino)vol->unlink(s->path,0);
    s->ino=0;
}
static void page65(Store65 *s,u8 op,u8 number,void *buf){
    u8 bank=s->first+(number>>4);
    u32 pos;
    if(number<s->ram){
        os->aux(op,os->monitor->bankmap[bank],
                (bank<5?0x40:0xa0)+2*(number&15),buf);
        return;
    }
    pos=(u32)(number-s->ram)<<9;
    if(!s->ino){
        if(op==1||vol->find(s->path))PAGE_ERROR("scratch unavailable");
        s->ino=vol->create(s->path,0);
        if(!s->ino)PAGE_ERROR("scratch create");
    }
    if((op==1?vol->read(s->ino,pos,buf,512):
              vol->write(s->ino,pos,buf,512))!=512)PAGE_ERROR("scratch I/O");
}
/* Each 512-byte page stores 28 names and their hash-chain links.
 * Index zero terminates a chain, so links store the real index plus one.
 * A returned pointer is valid only until the next table access. */
typedef struct {Name65 name[28];u16 link[28];} Bucket65;
static u16 heads65[256],count65;
static u8 active65=255,dirty65;
#define BUCKET ((Bucket65*)0x0a00)
static Name65 *entry65(u16 id,u8 writing){
    u8 number=id/28;
    if(number!=active65){
        if(dirty65)page65(&table65,2,active65,BUCKET);
        if(id==count65&&!(id%28))memset(BUCKET,0,512);
        else page65(&table65,1,number,BUCKET);
        active65=number;dirty65=0;
    }
    if(writing)dirty65=1;
    return &BUCKET->name[id%28];
}
static u16 search65(char *name,u8 create){
    u8 hash=0;
    u16 link,id;
    char *p=name;
    Name65 *sym;
    while(*p)hash=hash*33+*p++;
    link=heads65[hash];
    while(link){
        id=link-1;
        sym=entry65(id,0);
        if(!strcmp(sym->name,name))return id;
        link=BUCKET->link[id%28];
    }
    if(!create)return count65;
    if(count65==MAXSYM)PAGE_ERROR("symbol table exceeds a.out");
    id=count65;
    sym=entry65(id,1);
    strcpy(sym->name,name);
    sym->type='?';
    BUCKET->link[id%28]=heads65[hash];
    heads65[hash]=++count65;
    return id;
}
