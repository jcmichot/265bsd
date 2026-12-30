/* V7 SAVE. No yield or intervening guest execution is allowed between
 * staging and publication. A directory record never straddles a block. */
#include "lib.h"
#include "aplsave.h"
#include "aplpages.h"
Xapi *os;
static char tmp[112];
static u8 data[512],check[512];
typedef struct { u16 ino; char name[14]; } Entry;
static Entry staged,target;
static u16 dir;
static u8 locate(Entry *entry,u16 *at){
    u32 size=vol->size(dir);
    u16 off,n,i;
    if(size>65520UL)return 0;
    for(off=0;off<size;off+=n){
        n=(u16)size-off;
        if(n>512)n=512;
        if(vol->read(dir,off,data,n)!=n)return 0;
        for(i=0;i<n;i+=16){
            if(!memcmp(data+i,entry,16)){*at=off+i;return 1;}
        }
    }
    return 0;
}
/* Read back the publication record even when the controller reported
 * an error. An uncertain commit must never free the new data blocks. */
static u8 publish(u16 off,Entry *after,Entry *before){
    Entry current;
    vol->write(dir,off,after,16);
    if(vol->read(dir,off,&current,16)!=16)return 2;
    if(!memcmp(&current,after,16))return 1;
    return !memcmp(&current,before,16)?0:2;
}
/* Swap both inode numbers in one block whenever the entries share it.
 * Otherwise detach the staging name first. On a crash this can leave
 * an orphan, never an uncounted second link to the new inode. */
static u8 exchangeNames(u16 at,u16 from){
    u16 first,n;
    Entry dest,retired,empty;
    u8 result;
    dest=target;dest.ino=staged.ino;
    retired=staged;retired.ino=target.ino;
    if((at>>9)==(from>>9)){
        first=at&0xfe00;
        n=(u16)vol->size(dir)-first;
        if(n>512)n=512;
        if(vol->read(dir,first,data,n)!=n)return 0;
        memcpy(check,data,n);
        memcpy(data+(at-first),&dest,16);
        memcpy(data+(from-first),&retired,16);
        vol->write(dir,first,data,n);
        if(vol->read(dir,first,SECTOR,n)!=n)return 3;
        if(!memcmp(check,SECTOR,n))return 0;
        return memcmp(data,SECTOR,n)?3:1;
    }
    memset(&empty,0,16);
    result=publish(from,&empty,&staged);
    if(!result)return 0;
    if(result!=1)return 3;
    result=publish(at,&dest,&target);
    if(result==2)return 3;
    if(publish(from,result?&retired:&staged,&empty)!=1)return 3;
    return result;
}
u8 overlayMain(void){
    char *leaf;
    u16 old,fresh,at=0,from,n,pos;
    u8 i,result;
    Entry dest;
    os=JOB->api;
    strcpy(tmp,JOB->path);
    leaf=strrchr(tmp,'/');
    if(!leaf)return 0;
    memcpy(target.name,leaf+1,strlen(leaf+1));
    leaf++;dir=JOB->dir;
    if(!dir||!(vol->mode(dir)&0200))return 0;
    old=JOB->old;
    if(old){
        if(!(vol->mode(old)&0200))return 0;
        target.ino=LOCALINO(old);
        if(!locate(&target,&at))return 0;
    }
    strcpy(leaf,".bas.tmp0");
    for(i=0;i<10;i++){
        leaf[8]='0'+i;
        if(strcmp(tmp,JOB->path)&&!vol->find(tmp))break;
    }
    if(i==10||!(fresh=vol->create(tmp,0)))return 0;
    staged.ino=LOCALINO(fresh);
    strcpy(staged.name,leaf);
    if(!locate(&staged,&from))goto abort;
    for(pos=0;pos<JOB->length;pos+=n){
        n=JOB->length-pos;if(n>512)n=512;
        if(!programBlock(pos>>9,data,n)||vol->write(fresh,pos,data,n)!=n||
           vol->read(fresh,pos,check,n)!=n||memcmp(data,check,n))goto abort;
    }
    if(vol->size(fresh)!=JOB->length)goto abort;
    dest=target;dest.ino=staged.ino;
    if(!old){
        result=publish(from,&dest,&staged);
        if(!result)goto abort;
        return result==1?1:3;
    }
    result=exchangeNames(at,from);
    if(!result)goto abort;
    if(result!=1||!vol->unlink(tmp,0))return 3;
    return 1;
abort:
    vol->unlink(tmp,0);
    return 0;
}
