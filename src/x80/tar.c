/* Adaptation du format et du checksum de tar V7 (contrib/v7/tar/tar.c).
 * Copyright (C) Caldera International Inc. 2001-2002. LICENSE-Caldera.txt.
 * E/S par blocs, sans tampon d'archive en mémoire. */
#include "lib.h"
#include <setjmp.h>
#define TBLOCK 512
#define EQ(a,b) (!strcmp(a,b))
#define W(p) (*(u16*)(p))
static union {
    char dummy[TBLOCK];
    struct {
        char name[100],mode[8],uid[8],gid[8],size[12],mtime[12],sum[8];
        char type,link[100];
    } h;
} block;
#define H block.h
static char path[101],member[101];
static u16 archive,partial;
static u32 offset;
static u8 verbose;
static jmp_buf trap;
static void die(const char *s){
    outs("tar: ");puts80(s);longjmp(trap,1);
}
static u16 checksum(void){
    u16 i,sum=0;
    memset(H.sum,' ',8);
    for(i=0;i<TBLOCK;i++)sum+=(u8)block.dummy[i];
    return sum;
}
static void octal(char *p,u8 width,u32 n){
    p[--width]=0;
    while(width){p[--width]='0'+(n&7);n>>=3;}
}
static u32 number8(char *p,u8 width){
    u32 n=0;
    while(width&&*p==' '){width--;p++;}
    while(width--&&*p&&*p!=' '){
        if(*p<'0'||*p>'7'||n>0x1fffffffUL)die("bad octal field");
        n=(n<<3)+(*p++-'0');
    }
    return n;
}
static void record(u8 writing){
    u16 n=writing?vol->write(archive,offset,&block,512):vol->read(archive,offset,&block,512);
    if(n!=512)die(writing?"write error":"short archive");
    offset+=512;
}
static void putfile(u8 depth){
    u16 ino=vol->find(path),n,len=strlen(path);
    u32 size,at;
    u8 node[64],dir;
    struct {u16 ino;char name[15];} ent;
    char *s=path;
    if(ino==archive)return;
    if(depth>10||!ino||ino>8192||!os->getinode(ino,node,0))die("bad source");
    size=vol->size(ino);dir=(W(node)&DIR)!=0;
    while(*s=='/')s++;
    if(!*s||strlen(s)+dir>=100)die("bad path");
    memset(&block,0,512);strcpy(H.name,s);
    if(dir)strcat(H.name,"/");
    if(verbose)puts80(H.name);
    octal(H.mode,8,W(node)&0777);octal(H.uid,8,W(node+4));octal(H.gid,8,W(node+6));
    octal(H.size,12,dir?0:size);
    octal(H.mtime,12,((u32)W(node+56)<<16)|W(node+58));
    octal(H.sum,7,checksum());record(1);
    if(dir){
        ent.name[14]=0;
        for(at=0;at<size;at+=16){
            if(vol->read(ino,at,&ent,16)!=16)die("directory read");
            if(!ent.ino||EQ(ent.name,".")||EQ(ent.name,".."))continue;
            if(len+1+strlen(ent.name)>=100)die("name too long");
            path[len]='/';strcpy(path+len+1,ent.name);
            putfile(depth+1);path[len]=0;
        }
    }else for(at=0;at<size;at+=512){
        if(!(at&4095))os->yieldCPU();
        n=size-at>512?512:(u16)(size-at);
        if(n<512)memset(&block,0,512);
        if(vol->read(ino,at,&block,n)!=n)die("file read");
        record(1);
    }
}
/* Valider le chemin entier avant de créer le premier répertoire. */
static void parents(char *s,u8 dir){
    char *p=s,*q;
    u16 i;
    if(!*s||*s=='/')die("absolute path");
    while(p){
        q=strchr(p,'/');
        i=q?q-p:strlen(p);
        if(!i||i>14||(i==2&&p[0]=='.'&&p[1]=='.'))die("unsafe name");
        p=q?q+1:0;
    }
    for(p=s;*p;p++)if(*p=='/'){
        *p=0;
        i=vol->find(s);
        if(!i)i=vol->create(s,1);
        if(!i||i>8192||!(vol->mode(i)&DIR))die("cannot create directory");
        *p='/';
    }
    i=vol->find(s);
    if(dir){
        if(!i)i=vol->create(s,1);
        if(!i||i>8192||!(vol->mode(i)&DIR))die("directory conflict");
    }else if(i||!(partial=vol->create(s,0)))die("destination exists or unavailable");
}
static void unpack(u8 extract,int count,char **args){
    u32 size,at,sum,end=vol->size(archive);
    u16 i,n,mode;
    u8 dir,keep;
    for(;;){
        os->yieldCPU();
        record(0);
        if(!*H.name){
            for(i=0;i<512;i++)if(block.dummy[i])die("invalid end marker");
            record(0);
            for(i=0;i<512;i++)if(block.dummy[i])die("missing end marker");
            return;
        }
        sum=number8(H.sum,8);
        if(sum!=checksum())die("directory checksum error");
        memcpy(member,H.name,100);member[100]=0;
        n=strlen(member);dir=H.type=='5'||member[n-1]=='/';
        if(member[n-1]=='/')member[n-1]=0;
        if(H.type&&H.type!='0'&&H.type!='5')die("unsupported member type");
        size=number8(H.size,12);mode=number8(H.mode,8);
        if(size>end-offset||(dir&&size))die("bad member size");
        keep=!count;
        for(i=0;i<count;i++)if(EQ(member,args[i]))keep=1;
        if(keep){
            if(verbose){dec80(size,8);putchar(' ');}
            if(verbose||!extract){outs(member);puts80(dir?"/":"");}
        }
        if(!keep||!extract){offset+=(size+511)&~511UL;continue;}
        parents(member,dir);
        if(dir)continue;
        for(at=0;at<size;at+=512){
            record(0);n=size-at>512?512:(u16)(size-at);
            if(vol->write(partial,at,&block,n)!=n)die("file write");
        }
        if((mode&0111)&&!os->chmodx(partial))die("cannot set executable");
        partial=0;
    }
}
int program(int argc,char **argv){
    char *p,op=0;
    u8 f=0,i;
    if(setjmp(trap)){
        if(partial)vol->unlink(member,0);
        return 1;
    }
    if(argc<3)goto usage;
    p=argv[1];if(*p=='-')p++;
    for(;*p;p++){
        if(*p=='f')f=1;
        else if(*p=='v')verbose=1;
        else if(!op&&strchr("ctx",*p))op=*p;
        else goto usage;
    }
    if(!f||!op)goto usage;
    archive=vol->find(argv[2]);
    if(op=='c'){
        if(argc==3||archive)die("new archive and sources required");
        archive=vol->create(argv[2],0);
        if(!archive)die("cannot create");
        partial=archive;
        if(strlen(argv[2])>99){vol->unlink(argv[2],0);return 1;}
        strcpy(member,argv[2]);
        for(i=3;i<argc;i++){
            if(strlen(argv[i])>=100)die("path too long");
            strcpy(path,argv[i]);
            while(strlen(path)>1&&path[strlen(path)-1]=='/')path[strlen(path)-1]=0;
            putfile(0);
        }
        memset(&block,0,512);record(1);record(1);partial=0;
    }else{
        if(!archive)die("cannot open");
        unpack(op=='x',argc-3,argv+3);
    }
    return 0;
usage:
    puts80("usage: tar [cxt]v'f' archive [files]");return 2;
}
