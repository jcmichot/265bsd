/* ProDOS: créer une nouvelle chaîne avant de remplacer l'entrée existante.
 * L'ancienne chaîne reste allouée jusqu'à la publication du catalogue.
 * Les noms et les chemins passent par la même résolution que le VFS. */
#include <ctype.h>
#define WRITER65
#include "media.h"
#include "multi.h"
#define PW(p) MW(p)
static u8 bitmap65[512],catalog[512],data65[512],index65[512],prior65[512];
static u16 mapBlock,volumeBlocks,oldKey,oldCount,freeBlock,freeOffset,dirHead;
static u8 *record65,exists65;
static u8 get65(u16 n,u8 *buf){
    return n>=2&&n<volumeBlocks&&mediaRead(proDrive,n,buf);
}
static u8 bit65(u16 b){return 128>>(b&7);}
static u8 allocated(u16 b){
    return b>=7&&b<volumeBlocks&&b<4096&&(b<mapBlock||b>mapBlock+(volumeBlocks-1)/4096)&&!(bitmap65[b>>3]&bit65(b));
}
static u16 alloc65(void){
    u16 i;
    for(i=7;i<volumeBlocks&&i<4096;i++){
        if(i>=mapBlock&&i<mapBlock+1+(volumeBlocks-1)/4096)continue;
        if(bitmap65[i>>3]&bit65(i)){
            bitmap65[i>>3]&=~bit65(i);return i;
        }
    }
    return 0;
}
static u16 oldData(u16 i){
    return oldCount==1?oldKey:prior65[i]+256u*prior65[256+i];
}
static u8 lookup65(u16 first,char *name){
    u16 b=first,prev=0,steps=0,j;
    u8 i,*e,len=strlen(name);
    freeBlock=0;
    while(b){
        if(++steps>52||!get65(b,catalog)||PW(catalog)!=prev)return 0;
        for(i=prev?0:1;i<13;i++){
            e=catalog+4+i*39;
            if(!(*e>>4)){
                if(!freeBlock){freeBlock=b;freeOffset=e-catalog;}
            }else if((*e&15)==len){
                for(j=0;j<len&&toupper(e[1+j])==name[j];j++);
                if(j==len){freeBlock=b;freeOffset=e-catalog;return 2;}
            }
        }
        prev=b;b=PW(catalog+2);
    }
    return freeBlock?1:0;
}
static u8 proTarget(char *path){
    char *end=strrchr(path,'/');
    u16 d;
    if(!end)d=*os->cwd;
    else{
        *end=0;d=vol->find(*path?path:"/");*end='/';
    }
    return d>16384&&d<32768u&&(vol->mode(d)&DIR)&&loadPoint(MSERIAL(d))&&*os->proMounted==2;
}
static u8 proSave(char *path,char *value,u8 append,u16 source){
    char full[160],*s,*part,*sep;
    u16 key=0,count,block,i,j,n,amount,previous=0;
    u32 len,offset,from=0;
    u8 found,type;
    if(source>16384)return 0; /* Never switch volumes mid-transaction. */
    if(!mediaRW(proDrive)||os->busy())return 0;
    if(*path=='/')strcpy(full,path);
    else{
        if(strlen(os->cwdName)+strlen(path)+2>sizeof(full))return 0;
        strcpy(full,os->cwdName);strcat(full,"/");strcat(full,path);
    }
    n=strlen(os->point);
    if(strncmp(full,os->point,n)||full[n]!='/')return 0;
    volumeBlocks=capacity65(proDrive);
    if(!get65(2,catalog)||catalog[4]<0xf1||PW(catalog+41)>volumeBlocks||
       catalog[35]!=39||catalog[36]!=13||!(catalog[34]&2))return 0;
    volumeBlocks=PW(catalog+41);mapBlock=PW(catalog+39);
    /* Refuse an inconsistent allocation map before reserving any blocks. */
    if(mapBlock<6||mapBlock>=volumeBlocks||!get65(mapBlock,bitmap65)||
       (bitmap65[0]&0xfe))return 0;
    dirHead=2;part=full+n+1;
    for(;;){
        sep=strchr(part,'/');if(sep)*sep=0;
        if(!isalpha(*part)||strlen(part)>14)return 0;
        for(s=part;*s;s++){
            if(!isalnum(*s)&&*s!='.')return 0;
            *s=toupper(*s);
        }
        found=lookup65(dirHead,part);if(!found)return 0;
        if(!sep)break;
        if(found!=2||(catalog[freeOffset]>>4)!=13||!(catalog[freeOffset+30]&2))return 0;
        dirHead=PW(catalog+freeOffset+17);part=sep+1;
    }
    if(!get65(freeBlock,catalog))return 0;
    record65=catalog+freeOffset;exists65=found==2;
    if(exists65){
        type=*record65>>4;
        if(!(record65[30]&2)||(type!=1&&type!=2))return 0;
        oldKey=PW(record65+17);oldCount=PW(record65+19);
        if(!allocated(oldKey)||!oldCount||oldCount>257)return 0;
        /* Only replace dense files whose EOF agrees with the index. */
        len=PW(record65+21)+65536UL*record65[23];
        if(type==1&&(oldCount!=1||len>512))return 0;
        if(type==2&&((len+511)>>9)!=oldCount-1)return 0;
        if(type==2){
            if(oldCount<2||!get65(oldKey,prior65))return 0;
            for(i=0;i<oldCount-1;i++){
                block=oldData(i);
                if(!allocated(block)||block==oldKey)return 0;
                for(j=0;j<i;j++)if(oldData(j)==block)return 0;
            }
        }
        if(append){
            previous=vol->find(path);if(!previous)return 0;
            from=vol->size(previous);
        }
    }else{
        memset(record65,0,39);
        record65[16]=source?6:4;record65[30]=0xc3;PW(record65+37)=dirHead;
    }
    len=source?vol->size(source):from+strlen(value)+1;
    if(len>131072UL)return 0;
    count=(len+511)>>9;if(!count)count=1;
    if(count>1){key=alloc65();if(!key)return 0;}
    for(i=0;i<count;i++){
        block=alloc65();if(!block)return 0;
        offset=(u32)i<<9;
        n=len-offset>512?512:(u16)(len-offset);
        memset(data65,0,512);
        if(source){
            if(n&&vol->read(source,offset,data65,n)!=n)return 0;
        }else{
            amount=offset>=from?0:from-offset>512?512:(u16)(from-offset);
            if(amount&&vol->read(previous,offset,data65,amount)!=amount)return 0;
            for(j=amount;j<n;j++)data65[j]=offset+j+1==len?13:*value++;
        }
        if(!mediaWrite(proDrive,block,data65))return 0;
        if(count==1)key=block;
        else{index65[i]=block;index65[256+i]=block>>8;}
    }
    if(count>1&&!mediaWrite(proDrive,key,index65))return 0;
    *record65=(count==1?16:32)|strlen(part);
    memcpy(record65+1,part,strlen(part));PW(record65+17)=key;
    PW(record65+19)=count+(count>1);PW(record65+21)=len;record65[23]=len>>16;
    if(!exists65&&dirHead==freeBlock)PW(catalog+37)++;
    if(!mediaWrite(proDrive,mapBlock,bitmap65)||!mediaWrite(proDrive,freeBlock,catalog))return 0;
    if(!exists65&&dirHead!=freeBlock){
        if(!get65(dirHead,catalog))return 0;
        PW(catalog+37)++;
        if(!mediaWrite(proDrive,dirHead,catalog))return 0;
    }
    if(exists65){
        for(i=0;i<oldCount-1;i++){
            block=oldData(i);bitmap65[block>>3]|=bit65(block);
        }
        bitmap65[oldKey>>3]|=bit65(oldKey);
        if(!mediaWrite(proDrive,mapBlock,bitmap65))return 0;
    }
    strcpy((char*)0x7100,"@refresh");os->monitor->m->refresh=9;
    return 1;
}
