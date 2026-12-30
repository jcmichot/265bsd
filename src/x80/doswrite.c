/* DOS 3.3 sector writer. Reserve a complete replacement before changing
 * the catalog. A failed write before publication leaves the old chain live. */
#include "lib.h"
#include <ctype.h>
#define WRITER65
#include "media.h"
#include "multi.h"
#ifdef APPLE_SAVE
#include "aplsave.h"
#include "aplpages.h"
#include "apltxtblock.h"
Xapi *os;
#else
#include "dosjob.h"
#endif
static u8 vt[256],cat[256],ts[256],page[512],chunk[512],seen[70],prior[70];
static u8 raw,kind,exists,entryOff;
static u16 entrySector,old,source,length,previous;
static char name[15],*value;

/* SmartPort exposes pairs of sectors in ProDOS or DOS image order. */
static u8 sectorIO(u16 id,u8 *bytes,u8 put){
    u8 s=id&15;
    u8 *half;
    if(!id||id>=560)return 0;
    if(!raw&&s&&s!=15)id=(id&0xfff0)+15-s;
    if(!mediaRead(proDrive,id>>1,page))return 0;
    half=page+((id&1)?256:0);
    if(!put){memcpy(bytes,half,256);return 1;}
    memcpy(half,bytes,256);
    return mediaWrite(proDrive,id>>1,page);
}
static u8 mask(u16 id){return 1<<(id&7);}
/* DOS stores the high eight sector bits first in each four-byte map. */
static u8 *bits(u16 id){return vt+57+(id>>4)*4-((id>>3)&1);}
static u8 claim(u16 id,u8 retiring){
    u8 m=mask(id);
    if(id<48||id>=560||(seen[id>>3]&m)||(*bits(id)&m))return 0;
    seen[id>>3]|=m;
    if(retiring)prior[id>>3]|=m;
    return 1;
}
static u16 allocSector(void){
    u16 id;
    for(id=48;id<560;id++){
        if((id>>4)==17)continue;
        if(*bits(id)&mask(id)){
            *bits(id)&=~mask(id);
            return id;
        }
    }
    return 0;
}
static void pair(u8 *p,u16 id){p[0]=id>>4;p[1]=id&15;}
static u16 address(u8 *p){
    if(p[0]>=35||p[1]>=16)return 560;
    return 16*p[0]+p[1];
}
static u8 matches(u8 *p){
    u8 i,n=strlen(name);
    for(i=0;i<30;i++)if(toupper(p[i]&127)!=(i<n?name[i]:' '))return 0;
    return 1;
}
#ifdef APPLE_SAVE
/* Text in the DOS mount has a second, normalized copy in the V7 index.
 * A flush is at most 80 bytes, so it spans at most two sectors. Resolve
 * both mappings before touching either copy. No logical size change. */
static u16 sectors[2],shadow[2];
static u8 inIndex(u16 id){return id>=1030&&id<994+INDEXSPAN;}
static u8 patch33(void){
    u16 base=MBASE[MSLOT],ino=LOCALINO(JOB->old)-1;
    u16 first=JOB->dir>>8,last=(JOB->dir+JOB->aux-1)>>8;
    u16 i,j,b,id,at;
    u8 *node;
    if(ino>=107||!os->block(1,base+(ino>>3),chunk))return 0;
    node=chunk+64*(ino&7);
    if(node[51]||MW(node+8)||MW(node+10)!=length)return 0;
    for(i=first;i<=last;i++){
        b=i>>1;
        if(b<10)id=MW(node+13+3*b);
        else{
            id=MW(node+43);
            if(!inIndex(id)||!os->block(1,base+id-994,page))return 0;
            id=MW(page+2+4*(b-10));
        }
        if(!inIndex(id)||!sectors[i-first])return 0;
        shadow[i-first]=base+id-994;
    }
    for(i=first;i<=last;i++){
        id=sectors[i-first];
        b=shadow[i-first];
        if(!sectorIO(id,ts,0)||!os->block(1,b,chunk))return 0;
        for(j=0;j<JOB->aux;j++){
            at=JOB->dir+j;
            if((at>>8)!=i)continue;
            chunk[at&511]=JOB->tail[j];
            ts[at&255]=(JOB->tail[j]==10?13:JOB->tail[j])|128;
        }
        if(!sectorIO(id,ts,1)||!os->block(2,b,chunk))return 0;
    }
    JOB->index=0;
    return 1;
}
#endif
static u8 inspect(void){
    u16 id,link,j,b,off;
    u8 *e,same;
    if(!sectorIO(272,vt,0)||vt[1]!=17||vt[2]!=15||vt[39]!=122||
       vt[52]!=35||vt[53]!=16||MW(vt+54)!=256||!claim(272,0))return 0;
    if(!sectorIO(287,cat,0))return 0;
    if(cat[1]==17&&cat[2]==14){
        if(!sectorIO(286,ts,0))return 0;
        if(ts[1]!=17||ts[2]!=13){
            raw=1;
            if(!sectorIO(286,ts,0)||ts[1]!=17||ts[2]!=13)return 0;
        }
    }
    /* Reject cycles, overlapping chains and live sectors marked free. */
    for(id=287;id;id=address(cat+1)){
        if((id>>4)!=17||!claim(id,0)||!sectorIO(id,cat,0))return 0;
        for(off=11;off<246;off+=35){
            e=cat+off;
            if(!e[0]||e[0]==255){
                if(!entrySector){entrySector=id;entryOff=off;}
                continue;
            }
            same=matches(e+3);
            if(same){
                if(exists||e[2]!=kind)return 0; /* includes the lock bit */
                exists=1;entrySector=id;entryOff=off;
            }
            for(link=address(e);link;link=address(ts+1)){
                if(!claim(link,same)||!sectorIO(link,ts,0))return 0;
                for(j=12;j<256;j+=2){
                    /* Most T/S lists have an unused zero tail. */
                    if(!MW(ts+j))continue;
                    b=address(ts+j);
                    if(b&&!claim(b,same))return 0;
#ifdef APPLE_SAVE
                    if(same&&b&&JOB->text==TXT_ADD){
                        u16 rel=MW(ts+5)+((j-12)>>1)-(JOB->dir>>8);
                        if(rel<2)sectors[rel]=b;
                    }
#endif
                }
            }
        }
    }
    return entrySector!=0;
}
static u8 fill(u16 pos,u16 n){
#ifdef APPLE_SAVE
    if(JOB->text)return textBlock(pos,chunk,n,1);
    if(!programBlock(pos>>9,chunk,n))return 0;
#else
    u16 i,take;
    if(source)return vol->read(source,pos,chunk,n)==n;
    take=pos>=previous?0:previous-pos;
    if(take>n)take=n;
    if(take&&vol->read(old,pos,chunk,take)!=take)return 0;
    for(i=take;i<n;i++)chunk[i]=pos+i+1==length?10:*value++;
    for(i=0;i<n;i++)chunk[i]=(chunk[i]==10?13:chunk[i])|128;
#endif
    return 1;
}
static u8 save33(char *leaf){
    u16 start,link,next,id,j,pos=0,n,used=0,at=0,available=0,count=0;
    u8 *e,i;
    if(!*leaf||strlen(leaf)>14||os->busy()||!mediaRW(proDrive)||
       MKIND[MSLOT]!=4||MEND[MSLOT]!=995+INDEXSPAN)return 0;
    for(i=0;leaf[i];i++){
        if(!isalnum(leaf[i])&&leaf[i]!='.'&&leaf[i]!='_')return 0;
        name[i]=toupper(leaf[i]);
    }
    if(!isalpha(name[0])||!inspect()||(previous&&!exists))return 0;
#ifdef APPLE_SAVE
    if(JOB->text){
        if(exists!=(JOB->text!=TXT_NEW))return 0;
        if(JOB->text==TXT_CHECK){JOB->index=0;return 1;}
        if(JOB->text==TXT_ADD&&JOB->aux&&length==vol->size(JOB->old)&&
           sectors[0]&&((JOB->dir&255)+JOB->aux<=256||sectors[1]))return patch33();
        if(JOB->text==TXT_REMOVE||JOB->text==TXT_NAME){
            if(!sectorIO(entrySector,cat,0))return 0;
            e=cat+entryOff;
            if(JOB->text==TXT_NAME){
                memset(e+3,0xa0,30);
                for(i=0;JOB->tail[i];i++)e[3+i]=JOB->tail[i]|128;
                return sectorIO(entrySector,cat,1);
            }
            /* DOS saves the original track in the last name byte. */
            e[32]=e[0];e[0]=255;
            if(!sectorIO(entrySector,cat,1))return 0;
            goto releaseOld;
        }
    }
#endif
    start=link=allocSector();
    if(!link)return 0;
    do{
        memset(ts,0,256);
        MW(ts+5)=count;used++;
        for(j=12;j<256;j+=2){
            id=allocSector();if(!id)return 0;
            pair(ts+j,id);used++;count++;
            memset(check65,0,256);
            at=0;
            if(!pos&&kind){
                at=kind==2?2:4;
#ifdef APPLE_SAVE
                if(kind==4)MW(check65)=JOB->address;
#endif
                MW(check65+at-2)=length;
            }
            while(at<256&&pos<length){
                if(!available){
                    available=length-pos;
                    if(available>512)available=512;
                    if(!fill(pos,available))return 0;
                }
                n=256-at;if(n>available)n=available;
                memcpy(check65+at,chunk+(pos&511),n);
                at+=n;pos+=n;available-=n;
            }
            /* sectorIO copies the half-sector before readback verification. */
            if(!sectorIO(id,check65,1))return 0;
            if(pos==length)break;
        }
        next=0;
        if(pos<length){
            next=allocSector();if(!next)return 0;
            pair(ts+1,next);
        }
        if(!sectorIO(link,ts,1))return 0;
        link=next;
    }while(link);
    if(!sectorIO(entrySector,cat,0))return 0;
    e=cat+entryOff;pair(e,start);e[2]=kind;
    memset(e+3,0xa0,30);
    for(i=0;name[i];i++)e[3+i]=name[i]|128;
    MW(e+33)=used;
    if(!sectorIO(272,vt,1)||!sectorIO(entrySector,cat,1))return 0;
    if(!exists)return 1;
#ifdef APPLE_SAVE
releaseOld:
#endif
    for(id=48;id<560;id++)if(prior[id>>3]&mask(id))*bits(id)|=mask(id);
    return sectorIO(272,vt,1);
}
#ifdef APPLE_SAVE
u8 overlayMain(void){
    char *slash;
    os=JOB->api;kind=JOB->text?0:JOB->address?4:2;length=JOB->length;
    if(!loadPoint(JOB->slot))return 0;
    slash=strrchr(JOB->path,'/');
    return slash&&save33(slash+1);
}
#else
int program(int argc,char **argv){
    DosJob *job=DOSJOB;
    u32 size;
    if(!loadPoint(job->slot))return 1;
    source=job->source;old=job->old;value=job->value;
    if(source){kind=4;size=vol->size(source);}
    else{
        if(old){
            size=vol->size(old);
            if(size>65534UL)return 1;
            previous=size;
        }
        size=(u32)previous+strlen(value)+1;
    }
    if(size>65535UL)return 1;
    length=size;
    if(!save33(job->name)){puts80("DOS 3.3: WRITE ERROR");return 1;}
    strcpy((char*)0x7100,"@refresh");
    os->arguments=(char*)0x7100;os->command="/bin/dos33";
    os->monitor->m->refresh=7;
    return 0;
}
#endif
