/* DOS 3.3 catalog and V7 view. Refresh after a native sector commit. */
#include "lib.h"
#include "media.h"
#define PRODOS_TABLE
#include "multi.h"
#ifndef APPLE_INDEX
#include "fstab.h"
#else
#include "aplsave.h"
Xapi *os;
#endif
#define BASE MBASE[MSLOT]
#define FIRST 1026
#define LIMIT (994+INDEXSPAN)
/* loadPoint is finished before scan starts. Reuse its transfer page. */
#define disk mountPage
#ifdef APPLE_INDEX
#define catalog ((u8*)0xb900)
#define top ((u8*)0xba00)
#else
static u8 catalog[256],top[512];
#endif
static u8 list[256],data[512],ind[512];
static u8 nodes[512],seen[70],raw;
static u16 map33[560],next=FIRST+4,files,freeCount;
static char names[107][15];
#define dir data /* Directory export starts after the last file. */

static u16 sector(u8 t,u8 s){
    if(t>=35||s>=16)return 0;
    return 16*t+s;
}
static u8 read33(u16 id,u8 *buf){
    u8 s=id&15;
    if(!id||id>=560)return 0;
    if(!raw&&s&&s!=15)id=(id&0xfff0)+15-s;
    if(!mediaRead(proDrive,id>>1,disk))return 0;
    memcpy(buf,disk+((id&1)?256:0),256);
    return 1;
}
static u8 claim(u16 id){
    u8 mask=1<<(id&7);
    if(!id||id>=560||(seen[id>>3]&mask))return 0;
    seen[id>>3]|=mask;return 1;
}
static u8 page(u16 id,u8 *buf){
    return id>=FIRST&&id<LIMIT&&os->block(2,BASE+id-994,buf);
}
static u8 entry(u8 *e,u8 *node){
    u16 ts=sector(e[0],e[1]),i,j,count=0,skip=0,n,offset,ptr=0;u32 last=0;
    u8 kind=e[2]&127;
    u32 len,pos=0;
    memset(map33,0,sizeof(map33));
    while(ts){
        if(!claim(ts)||!read33(ts,list))return 0;
        offset=MW(list+5);
        for(i=0;i<122;i++){
            u8 *p=list+12+2*i;
            if(!p[0]&&!p[1])continue;
            if(offset>=560||offset+i>=560||map33[offset+i])return 0;
            j=sector(p[0],p[1]);
            if(!claim(j))return 0;
            map33[offset+i]=j;
            if(count<=offset+i)count=offset+i+1;
        }
        ts=sector(list[1],list[2]);
        if(list[1]&&!ts)return 0;
    }
    len=(u32)count*256;
    if(kind==1||kind==2||kind==4){
        if(!read33(map33[0],list))return 0;
        skip=kind==4?4:2;
        if((u32)MW(list+skip-2)+skip>len)return 0;
        len=MW(list+skip-2);
    }
    memset(node,0,64);
    MW(node)=0100444;MW(node+2)=1;node[51]=kind;
    /* Byte 50 is unused by these synthetic inodes. The text writer
     * rechecks the live catalog and allocation map on every flush. */
    if(!e[2])node[50]=0x57;

    /* DOS text has high-bit characters and CR line endings. Preserve
     * internal holes, trim the zero padding only at the end. */
    for(i=0;pos<len;i++){
        memset(data,0,512);
        for(j=0;j<512&&pos<len;j+=n){
            u32 at=pos+skip;
            offset=(u16)at&255;
            n=256-offset;
            if(n>512-j)n=512-j;
            if(n>len-pos)n=len-pos;
            ts=map33[(u16)(at>>8)];
            if(ts){
                if(!read33(ts,list))return 0;
                memcpy(data+j,list+offset,n);
            }
            pos+=n;
        }
        if(!kind){
            for(j=0;j<512;j++){
                data[j]&=127;
                if(data[j]==13)data[j]=10;
                if(data[j])last=(u32)i*512+j+1;
            }
        }
        if(!page(next,data))return 0;
        if(i<10)MW(node+13+3*i)=next++;
        else{
            u16 block=next++;
            j=(i-10)&127;
            if(!j){
                memset(ind,0,512);ptr=next++;
                if(i==10)MW(node+43)=ptr;
                else{
                    if(i==138){memset(top,0,512);MW(node+46)=next++;}
                    MW(top+2+4*((i-138)>>7))=ptr;
                    if(!page(MW(node+46),top))return 0;
                }
            }
            MW(ind+2+4*j)=block;
            if((j==127||pos==len)&&!page(ptr,ind))return 0;
        }
    }
    if(!kind&&count)len=last;
    MW(node+8)=len>>16;MW(node+10)=len;
    return 1;
}
static void alias33(u8 *e){
    char *name=names[files];
    u8 i,n=30,c;
    while(n&&(e[n-1]&127)==' ')n--;
    for(i=0;i<n&&i<14;i++){
        c=e[i]&127;
        if(c>='a'&&c<='z')c-=32;
        if(c<=32||c>=127||c=='/')c='_';
        name[i]=c;
    }
    name[i]=0;
    if(!n||!strcmp(name,".")||!strcmp(name,".."))strcpy(name,"FILE");
    for(i=0;i<files;i++)if(!strcmp(name,names[i]))break;
    if(n>14||i<files||strchr(name,'~')){
        n=strlen(name);if(n>11)n=11;
        name[n++]='~';name[n++]="0123456789ABCDEF"[files>>4];
        name[n++]="0123456789ABCDEF"[files&15];name[n]=0;
    }
}
static u8 scan(void){
    u16 id,i,j;
    u8 *e;
    if(!read33(272,list)||list[0x34]!=35||list[0x35]!=16||
       MW(list+0x36)!=256||list[0x27]!=122||list[1]!=17||!list[2])return 0;
    for(i=0;i<35;i++)for(j=0;j<16;j++)
        if(list[56+i*4+(j>>3)]&(1<<(j&7)))freeCount++;
    id=sector(17,list[2]);claim(272);
    /* Both layouts share sectors 0 and 15. Use the descending catalog
     * links on standard images to recognize a DOS-order flat file. */
    if(!id||!read33(id,catalog))return 0;
    if(catalog[1]==17&&catalog[2]==14){
        if(!read33(286,list))return 0;
        if(list[1]!=17||list[2]!=13){
            raw=1;
            if(!read33(286,list)||list[1]!=17||list[2]!=13)raw=0;
        }
    }
    while(id){
        if(!claim(id)||!read33(id,catalog))return 0;
        for(i=0;i<7;i++){
            e=catalog+11+35*i;
            if(!*e||*e==255)continue;
            if(files>=105)return 0;
            alias33(e+3);
            j=files+2;
            if(!entry(e,nodes+64*(j&7)))return 0;
            if((j&7)==7){
                if(!os->block(2,BASE+(j>>3),nodes))return 0;
                memset(nodes,0,512);
            }
            files++;
        }
        id=sector(catalog[1],catalog[2]);
        if(catalog[1]&&!id)return 0;
    }
    if(((files+2)&7)&&!os->block(2,BASE+((files+2)>>3),nodes))return 0;
    if(!os->block(1,BASE,nodes))return 0;
    MW(nodes+4)=freeCount;MW(nodes+64)=040555;MW(nodes+66)=2;
    MW(nodes+74)=16*(files+2);
    for(i=0;i<files+2;i++){
        j=16*(i&31);
        if(!j){memset(dir,0,512);MW(nodes+77+3*(i>>5))=FIRST+(i>>5);}
        MW(dir+j)=i<2?2:i+1;
        if(i<2)strcpy((char*)dir+j+2,i?"..":".");else memcpy(dir+j+2,names[i-2],14);
        if((j==496||i==files+1)&&!page(FIRST+(i>>5),dir))return 0;
    }
    return os->block(2,BASE,nodes);
}
#ifdef APPLE_INDEX
u8 overlayMain(void){
    os=JOB->api;
    if(!loadPoint(JOB->slot))return 0;
    if(scan())return 1;
    MROOT[MSLOT]=0; /* Never expose a partially rebuilt directory. */
    return 0;
}
#else
int program(int argc,char **argv){
    u16 ino;
    u8 drive,rw=0;
    if(argc==2&&!strcmp(argv[1],"@refresh")&&MKIND[MSLOT]==4){
        if(!scan()){MROOT[MSLOT]=0;puts80("DOS index error");return 1;}
        puts80("SAVED");return 0;
    }
    if(argc==5&&!strcmp(argv[1],"-o")&&!strcmp(argv[2],"rw")){
        rw=1;argv+=2;argc-=2;
    }
    if(argc!=3||argv[2][0]!='/'||strlen(argv[2])>45||
       !strcmp(argv[2],"/usr")||!strcmp(argv[2],"/bin")||os->busy())goto bad;
    drive=selector(vol->find(argv[1]));ino=vol->find(argv[2]);
    if(!drive||ino<=2||ino>8192||ino==devDir||ino==12||ino==19||
       ino==*os->cwd||!(vol->mode(ino)&DIR)||!reservePoint(drive,argv[2]))goto bad;
    if(rw&&!mediaRW(drive)){puts80("dos33: read-only device");return 1;}
    if(!scan()){puts80("dos33: invalid disk, sector chain or index full");return 1;}
    *os->mountIno=ino;strcpy(os->point,argv[2]);
    *os->secondEnd=LIMIT+rw;*os->proMounted=4;publishPoint();
    remember(argv[1],argv[2],"dos33",rw?"rw":"ro");resumeMount();
    puts80(rw?"DOS 3.3 RW":"DOS 3.3 RO");return 0;
bad:puts80("usage: mount -t dos33 [-o rw] device dir");return 1;
}

#endif
