/* Each ProDOS mount owns 84 index blocks on the primary disk. */
#include "lib.h"
#include "media.h"
#define PRODOS_TABLE
#include "multi.h"
#ifndef APPLE_INDEX
#include "fstab.h"
#endif
#define W(p) (*(u16*)(p))
#define INDEX_BASE (MBASE[MSLOT])
#define MAXINO 256
#define FIRST 1078
static u8 src[512],idx[512],nodes[512],dir[512],ind[512],dbl[512];
/* loadPoint and reservePoint finish before scanning. publishPoint
 * only updates the mount table and never consumes this page. */
#define master mountPage
static u16 total,used=2,next=1026,cached,keys[MAXINO+1],parents[MAXINO+1];
static u8 node[64],folder[64];
static u16 zero;

static u8 readBlock(u16 id,u8 *buf){
    u8 ok;
    if(id<2||id>=total)return 0;
    *os->drive=proDrive;
    ok=os->block(1,id,buf);
    *os->drive=0;
    return ok;
}
static u8 writePage(u16 b,u8 *buf){
    if(b<1026||b>=FIRST)return 0;
    return os->block(2,INDEX_BASE+32+b-1026,buf);
}
static u8 flushNodes(void){
    return !cached||os->block(2,INDEX_BASE+cached-1,nodes);
}
static u8 saveNode(u16 id,u8 *data){
    u16 page=1+(id-1)/8;
    if(page!=cached){
        if(!flushNodes())return 0;
        if(page<=32&&!os->block(1,INDEX_BASE+page-1,nodes))return 0;
        cached=page;
    }
    memcpy(nodes+64*((id-1)&7),data,64);
    return 1;
}
static u16 pointer(u8 *buf,u8 i){
    return buf[i]|((u16)buf[256u+i]<<8);
}
/* V7 emploie dix adresses directes puis des pages de 128 pointeurs.
 * Un index ProDOS stocke séparément les octets bas et hauts. */
static u8 fileNode(u8 *e){
    u16 key=W(e+17),id,i,count,b=0,top=0,k;
    u8 type=*e>>4;
    u32 len=W(e+21)+((u32)e[23]<<16);
    /* Un fichier étendu possède un mini-descripteur par fourche. */
    if(type==5){
        if(!readBlock(key,master))return 0;
        type=master[0];key=W(master+1);
        len=W(master+5)+((u32)master[7]<<16);
    }
    if(type<1||type>3)return 0;
    count=(len+511)>>9;
    if((type==1&&count>1)||(type==2&&count>256)||count>16522)return 0;
    memset(node,0,64);
    node[51]=e[16];
    /* Byte 50 is unused by these synthetic inodes. The text writer
     * rechecks the live catalog and allocation map on every flush. */
    if((*e>>4)<=2&&e[16]==4&&!W(e+31)&&(e[30]&2))node[50]=0x57;
 /* Native file type for file(1). */
    W(node)=0100444;W(node+2)=1;W(node+8)=len>>16;W(node+10)=len;
    if(type==3&&!readBlock(key,master))return 0;
    for(i=0;i<count;i++){
        id=key;
        if(type!=1){
            if(!(i&255)){
                k=type==3?pointer(master,i>>8):key;
                if(!k)memset(idx,0,512);
                else if(!readBlock(k,idx))return 0;
            }
            id=pointer(idx,i);
        }
        if(id){
            if(id<2||id>=total||id>=65535u-FIRST)return 0;
            id+=FIRST;
        }else{
            if(!zero){
                zero=next++;
                memset(dbl,0,512);
                if(!writePage(zero,dbl))return 0;
                if(top&&!os->block(1,INDEX_BASE+top-994,dbl))return 0;
            }
            id=zero;
        }
        if(i<10){W(node+13+3*i)=id;continue;}
        k=i-10;
        if(!(k&127)){
            b=next++;
            if(b>=FIRST)return 0;
            memset(ind,0,512);
            if(!k)W(node+43)=b;
            else{
                if(!top){
                    top=next++;W(node+46)=top;
                    memset(dbl,0,512);
                }
                W(dbl+2+4*((k>>7)-1))=b;
                if(!writePage(top,dbl))return 0;
            }
        }
        W(ind+2+4*(k&127))=id;
        if(((k&127)==127||i+1==count)&&!writePage(b,ind))return 0;
    }
    return saveNode(used,node);
}
static u8 add(u16 id,const char *name,u8 len){
    u16 n=W(folder+10),off=n&511;
    char alias[15];
    /* Un nom ProDOS de quinze caractères dépasse le champ V7. Le
     * caractère ~ est exclu des noms ProDOS, donc réservé aux alias. */
    if(len==15){
        memcpy(alias,name,11);alias[11]='~';
        alias[12]="0123456789ABCDEF"[((id-1)>>4)&15];
        alias[13]="0123456789ABCDEF"[(id-1)&15];
        name=alias;len=14;
    }
    if(len>14||n>=5120)return 0;
    if(!off){
        if(n&&!writePage(W(folder+13+3*((n-1)>>9)),dir))return 0;
        memset(dir,0,512);
        W(folder+13+3*(n>>9))=next++;
    }
    W(dir+off)=id;memcpy(dir+off+2,name,len);
    W(folder+10)=n+16;
    return 1;
}
static u8 scan(u16 self){
    u16 b=keys[self],prev=0,n=total,i,j;
    u8 *e,len;
    memset(folder,0,64);W(folder)=040555;W(folder+2)=2;
    if(!add(self,".",1)||!add(parents[self],"..",2))return 0;
    while(b&&n--){
        if(!readBlock(b,src)||W(src)!=prev)return 0;
        for(i=prev?0:1;i<13;i++){
            e=src+4+39*i;len=*e&15;
            if(!(*e>>4)||!len)continue;
            if(++used>MAXINO||!add(used,(char*)e+1,len))return 0;
            if((*e>>4)==13){
                for(j=2;j<used;j++)if(keys[j]==W(e+17))return 0;
                keys[used]=W(e+17);parents[used]=self;W(folder+2)++;
            }else if(!fileNode(e))return 0;
        }
        prev=b;b=W(src+2);
    }
    return !b&&writePage(W(folder+13+3*((W(folder+10)-1)>>9)),dir)&&saveNode(self,folder);
}
#ifdef APPLE_INDEX
#include "aplsave.h"
Xapi *os;
u8 overlayMain(void){
    u16 i;
    os=JOB->api;
    if(!loadPoint(JOB->slot))return 0;
#else
int program(int argc,char **argv){
    u16 i;
    u16 device;
    u8 rw=0;
    char *point;
    if(argc==2&&!strcmp(argv[1],"@refresh")&&*os->proMounted==2){
        point=os->point;rw=1;goto rebuild;
    }
    if(argc>=3&&!strcmp(argv[1],"-o")&&!strcmp(argv[2],"rw")){argc-=2;argv+=2;rw=1;}
    if(argc>=2&&!strcmp(argv[1],"rw")){argc--;argv++;rw=1;}
    device=argc>=2?vol->find(argv[1]):0;
    point=argc==3?argv[2]:"/pro";
    if(argc==2&&!strcmp(argv[1],"umount")){
        puts80("use umount /directory");return 2;
    }
    if(argc<2||argc>3||(strcmp(argv[1],"hd2")&&!selector(device))||
       point[0]!='/'||!point[1]||strlen(point)>45||point[strlen(point)-1]=='/'||
       !strcmp(point,"/dev")||!strcmp(point,"/ram")||!strcmp(point,"/net")||
       !strcmp(point,"/bin")||!strcmp(point,"/usr")||!strcmp(point,"/.")||!strcmp(point,"/..")){
        puts80("mount -t prodos device /directory");return 2;
    }
    if(os->busy()){puts80("device busy");return 1;}
    i=vol->find(point);
    if(!i&&argc==2)i=vol->create(point,1);
    if(i==12||i==19||i==devDir||i<=2||i>8192||!(vol->mode(i)&DIR)||i==*os->cwd){
        puts80("mount: missing or busy directory");return 1;
    }
    *os->mountIno=i;
    if(!reservePoint(!strcmp(argv[1],"hd2")?128:selector(device),point))return 1;
rebuild:
    if(rw&&!mediaRW(proDrive)){puts80("ProDOS: read-only device");return 1;}
#endif
    total=capacity65(proDrive);if(total==1)total=65535;

    if(!readBlock(2,src)||W(src)||src[4]<0xf1||src[35]!=39||src[36]!=13||
       W(src+41)>total||W(src+39)<3||W(src+39)>=W(src+41))goto bad;
    total=W(src+41);
    keys[2]=parents[2]=2;
    for(i=2;i<=used;i++)if(keys[i]&&!scan(i))goto bad;
    if(!flushNodes())goto bad;
#ifdef APPLE_INDEX
    return 1;
bad:
    MROOT[MSLOT]=0;
    return 0;
#else
    if(point==os->point){puts80("SAVED");return 0;}
    strcpy(os->point,point);
    *os->secondEnd=65535;*os->proMounted=rw?2:1;
    publishPoint();
    remember(argv[1],point,"prodos",rw?"rw":"ro");
    resumeMount();
    outs("ProDOS ");outs(point);puts80(rw?" RW":" RO");return 0;
bad:
    if(point==os->point)MROOT[MSLOT]=0;
    *os->secondEnd=0;*os->proMounted=0;
    puts80("ProDOS: invalid volume, unsupported entry or index full");return 1;
#endif
}
