/* Each auxiliary window belongs to the single active foreground image.
 * Bank 1 holds scheduler scratch and bank 8 contains tmpfs metadata.
 * Data never aliases the code cache, task snapshots or allocator extents. */
#include "lib.h"
#include "mb.h"
#include <setjmp.h>
#define CACHED REG(0x8007)
#define MODULES (*(u16*)0x800a)
#define STEM ((char*)0x800c)
#define EMPTY 65535u
static u16 owners[61],active;
static u8 victim;
static jmp_buf bailout;
#define INODE (*(u16*)0x8008)
#define WINDOW ((u8*)0xb000)
#define NONE 255
#define LIMIT 61
#define OBJECTS 16
#define DEPTH 12
typedef struct { u32 size; u8 tag,first; } Object;
static Object objects[OBJECTS];
static u8 links[LIMIT], valid[LIMIT], block[512];
static u8 count,available,depth,error;

static u8 bank(u8 frame){
    u8 index=frame+2;
    if(index>=8)index++;
    return os->monitor->bankmap[index];
}
static void page(u8 op,u8 frame,u8 part,void *buf){
    os->aux(op,bank(frame),0x10+part*2,buf);
}
/* Restore by logical module ID. A nested call can evict its parent. */
static u16 sourceFile(u16 id){
    static const char digits[]="0123456789abcdef";
    char path[18];
    if(!*STEM)return INODE;
    strcpy(path,"/lib/");
    memcpy(path+5,STEM,10);
    path[15]=digits[id>>7];
    path[16]=digits[(id>>3)&15];
    path[17]=0;
    return vol->find(path);
}
extern u8 bank_selector;
static void selectCode(u16 id){
    u8 i,frame;
    u16 node;
    u32 offset;
    if(id==active)return;
    for(frame=0;frame<CACHED;frame++)if(owners[frame]==id)break;
    if(frame==CACHED){
        frame=victim;
        if(++victim==CACHED)victim=0;
        node=sourceFile(id);
        offset=*STEM?4096UL*(id&7):12304UL+4096UL*id;
        /* Never return to an overwritten module on an I/O failure. */
        if(!node || vol->read(node,offset,WINDOW,4096)!=4096)
            longjmp(bailout,1);
        for(i=0;i<8;i++)page(2,frame,i,WINDOW+512u*i);
        owners[frame]=id;
    }
    bank_selector=bank(frame);
    active=id;
}
u8 mberror(void){return error;}
u16 mbcall(u16 id,mbfn fn,u16 arg){
    u16 parent=active;
    u16 result;
    if(id>=MODULES || (u16)fn<0x8000 || (u16)fn>=0xb000 || depth>=DEPTH){
        error=1;
        return 0;
    }
    depth++;
    selectCode(id);
    result=fn(arg);
    if(parent!=EMPTY)selectCode(parent);
    depth--;
    return result;
}
u32 mbfreebytes(void){return (u32)available<<12;}
mbptr mballoc(u32 bytes){
    u8 i,n,frame,*link;
    Object *obj;
    if(!bytes || bytes>mbfreebytes())return 0;
    for(i=0;i<OBJECTS;i++)if(!objects[i].size)break;
    if(i==OBJECTS)return 0;
    obj=objects+i;
    obj->size=bytes;
    obj->tag=((obj->tag+16)&240)|i;
    if(!obj->tag)obj->tag=16;
    link=&obj->first;
    n=(bytes+4095)>>12;
    available-=n;
    for(frame=CACHED;n;frame++){
        if(links[frame]!=NONE)continue;
        *link=frame;
        valid[frame]=0;
        link=links+frame;
        *link=LIMIT;
        n--;
    }
    return (u32)obj->tag<<24;
}
static Object *lookup(mbptr addr){
    u8 tag=addr>>24;
    Object *obj=objects+(tag&15);
    if(!obj->size || obj->tag!=tag)return 0;
    return obj;
}
u8 mbfree(mbptr addr){
    Object *obj=lookup(addr);
    u8 frame,next;
    if(!obj || (addr&0xffffffUL))return 0;
    frame=obj->first;
    while(frame!=LIMIT){
        next=links[frame];
        links[frame]=NONE;
        frame=next;
        available++;
    }
    obj->size=0;
    return 1;
}
static u8 transfer(u8 op,mbptr addr,u8 *buf,u16 left){
    Object *obj=lookup(addr);
    u32 pos=addr&0xffffffUL;
    u16 off,n;
    u8 frame,skip,part,mask;
    if(!obj || pos>obj->size || left>obj->size-pos)return 0;
    if(!left)return 1;
    frame=obj->first;
    skip=pos>>12;
    while(skip--)frame=links[frame];
    part=(pos>>9)&7;
    off=(u16)pos&511;
    while(left){
        mask=1<<part;
        n=512-off;
        if(n>left)n=left;
        /* Full blocks go directly between the user buffer and AUX. */
        if(n==512 && (op==2 || (valid[frame]&mask))){
            page(op,frame,part,buf);
        }else{
            if(valid[frame]&mask)page(1,frame,part,block);
            else memset(block,0,512);
            if(op==1)memcpy(buf,block+off,n);
            else{
                memcpy(block+off,buf,n);
                page(2,frame,part,block);
            }
        }
        if(op==2)valid[frame]|=mask;
        left-=n;buf+=n;off=0;
        if(++part==8){frame=links[frame];part=0;}
    }
    return 1;
}
u8 mbread(mbptr addr,void *buf,u16 n){return transfer(1,addr,buf,n);}
u8 mbwrite(mbptr addr,const void *buf,u16 n){return transfer(2,addr,(u8*)buf,n);}

/* Allocate new frames only. Failure leaves the existing chain intact.
 * Unwritten sectors read as zero. Growth within a partially used sector
 * follows realloc semantics and does not promise zeroed bytes. */
u32 mbsize(mbptr base){
    Object *obj=lookup(base);
    return obj && !(base&0xffffffUL)?obj->size:0;
}
mbptr mbcalloc(u32 count,u32 size){
    if(!size || count>mbfreebytes()/size)return 0;
    return mballoc(count*size);
}
mbptr mbrealloc(mbptr base,u32 bytes){
    Object *obj;
    u8 n,old,i,frame,next,*link;
    if(!base)return mballoc(bytes);
    if(!bytes){mbfree(base);return 0;}
    obj=lookup(base);
    if(!obj || (base&0xffffffUL) || bytes>4096UL*LIMIT)return 0;
    old=(obj->size+4095)>>12;
    n=(bytes+4095)>>12;
    if(n>old+available)return 0;
    link=&obj->first;
    for(i=0;i<old && i<n;i++)link=links+*link;
    if(old>n){
        frame=*link;
        *link=LIMIT;
        while(frame!=LIMIT){
            next=links[frame];links[frame]=NONE;
            available++;frame=next;
        }
    }else{
        for(frame=CACHED;old<n;frame++){
            if(links[frame]!=NONE)continue;
            *link=frame;valid[frame]=0;
            link=links+frame;*link=LIMIT;
            old++;available--;
        }
    }
    obj->size=bytes;
    return base;
}
/* Preflight both ranges before writing. Copy backwards on overlap. */
u8 mbmove(mbptr dst,mbptr src,u32 len){
    static u8 buffer[128];
    Object *a=lookup(src),*b=lookup(dst);
    u32 start=src&0xffffffUL,end=dst&0xffffffUL,offset=0;
    u16 n;
    u8 reverse=a==b && end>start;
    if(!a||!b||start>a->size||end>b->size||
        len>a->size-start||len>b->size-end)return 0;
    while(len){
        n=len>sizeof(buffer)?sizeof(buffer):len;
        len-=n;
        if(reverse)offset=len;
        if(!mbread(src+offset,buffer,n)||!mbwrite(dst+offset,buffer,n))return 0;
        offset+=n;
    }
    return 1;
}

/* No user code runs until the complete module set has been validated. */
extern int mbmain(int,char **);
int program(int argc,char **argv){
    u16 id,node,n;
    count=*os->banks;
    /* A suspended GNU session retains the high banks until exit. */
    if(count==64 && *os->monitor->capacity==35)count=36;
    if(count<3 || count>64 || memcmp((void*)0x8003,"MB1",3))return 1;
    count-=count>8?3:2;
    if(REG(0x8016)&128){
        u8 data=REG(0x8016)&127;
        if(data>=count)return 1;
        CACHED=MODULES<count-data?MODULES:count-data;
    }
    if(CACHED>count || CACHED>MODULES || (MODULES&&!CACHED) ||
       MODULES>1024 || (!*STEM && MODULES>12) ||
       vol->size(INODE)!=12304UL+(*STEM?0:4096UL*MODULES)){
        puts80("invalid multi-bank image");return 1;
    }
    if(*STEM)for(id=0;id<MODULES;id+=8){
        node=sourceFile(id);
        n=MODULES-id;
        if(!node || vol->size(node)!=4096UL*(n>8?8:n)){
            puts80("invalid module pack");return 1;
        }
    }
    available=count-CACHED;
    active=EMPTY;
    memset(owners,255,sizeof(owners));
    memset(links,NONE,sizeof(links));
    if(setjmp(bailout)){puts80("module read error");return 1;}
    return mbmain(argc,argv);
}
