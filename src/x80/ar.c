/* Adaptation V7 ar.c, voir LICENSE-Caldera.txt. L'archive est reconstruite
 * séquentiellement avec un tampon de 512 octets. */
#include "archive.h"
#include "replace.h"
#define TEMP newPath
#define BACKUP oldPath
static u8 buf[512],seen[42],verbose;
static u16 dest;
static u32 writeAt;
static ArHeader h;
static char name[15];
static char *base(char *p){char *q=strrchr(p,'/');return q?q+1:p;}
static u8 appendData(void *p,u16 n){
    if(vol->write(dest,writeAt,p,n)!=n)return 0;
    writeAt+=n;return 1;
}
static u8 copyData(u16 src,u32 start,u32 size,u8 print){
    u16 n,j;
    while(size){
        n=size<512?(u16)size:512;
        if(vol->read(src,start,buf,n)!=n)return 0;
        if(print){for(j=0;j<n;j++)putchar(buf[j]);}
        else if(!appendData(buf,n))return 0;
        start+=n;size-=n;
    }
    return 1;
}
static u8 insert(char *path){
    u16 ino=vol->find(path);
    u32 size;
    if(!ino||ino>8192||ino==dest||!safeName(base(path))||
       !os->getinode(ino,buf,0)||!(W(buf)&REGULAR))return 0;
    size=vol->size(ino);
    memset(&h,0,sizeof(h));strncpy(h.name,base(path),14);
    memcpy(h.date,buf+56,4);
    h.mode=W(buf);h.uid=buf[4];h.gid=buf[6];
    h.size[0]=size>>16;h.size[1]=size;
    if(verbose)puts80(path);
    if(!appendData(&h,sizeof(h))||!copyData(ino,0,size,0))return 0;
    return !(size&1)||appendData("",1);
}
int program(int argc,char **argv){
    char *p,op=0,*path;
    u8 i,match,writing,exists,status=0,indexed=0;
    u16 src,magic=AR_MAGIC;
    u32 at=2,size,end;
    if(argc<3)goto usage;
    p=argv[1];if(*p=='-')p++;
    for(;*p;p++){
        if(*p=='v')verbose=1;
        else if(*p=='s')indexed=1;
        else if(*p=='c')continue;
        else if(!op&&strchr("rqdtpx",*p))op=*p;
        else goto usage;
    }
    if(!op)goto usage;
    writing=op=='r'||op=='q'||op=='d';
    if(writing&&argc<4)goto usage;
    path=argv[2];src=vol->find(path);exists=src!=0;
    if(src){
        if(vol->read(src,0,buf,2)!=2||W(buf)!=magic)goto bad;
        end=vol->size(src);
    }else if(op=='r'||op=='q')end=2;
    else goto bad;
    if(writing){
        if(!siblingPaths(path,".ar")||vol->find(TEMP)||vol->find(BACKUP)||EQ(path,TEMP)||EQ(path,BACKUP))goto bad;
        dest=vol->create(exists?TEMP:path,0);
        if(!dest)goto bad;
        if(!appendData(&magic,2))goto undo;
    }
    while(at<end){
        if(vol->read(src,at,&h,sizeof(h))!=sizeof(h))goto undo;
        memcpy(name,h.name,14);size=long7(h.size);
        at+=sizeof(h);
        if(!safeName(name)||size>end-at||(size&1)>end-at-size)goto undo;
        if(EQ(name,"__.SYMDEF")){at+=size+(size&1);continue;}
        for(i=3;i<argc;i++)if(EQ(base(argv[i]),name))break;
        match=i<argc||argc==3;
        if(i<argc)seen[i]=1;
        if(writing){
            if(op=='r'&&match){if(!insert(argv[i]))goto undo;}
            else if(op=='q'||!match){
                if(!appendData(&h,sizeof(h))||!copyData(src,at,size+(size&1),0))goto undo;
            }else if(verbose)puts80(name);
        }else if(match){
            if(op=='t'||verbose){
                if(verbose){dec80(size,8);putchar(' ');}
                puts80(name);
            }
            if(op=='p'&&!copyData(src,at,size,1))goto bad;
            if(op=='x'){
                if(vol->find(name)||!(dest=vol->create(name,0)))goto bad;
                writeAt=0;
                if(!copyData(src,at,size,0)||((h.mode&0111)&&!os->chmodx(dest))){
                    vol->unlink(name,0);goto bad;
                }
            }
        }
        at+=size+(size&1);
    }
    for(i=3;i<argc;i++){
        if(op=='q'||(op=='r'&&!seen[i])){
            if(!insert(argv[i]))goto undo;
        }else if(!seen[i]){outs(argv[i]);puts80(": not found");status=1;}
    }
    if(writing&&exists&&!publish(TEMP,path,BACKUP))goto undo;
    if(indexed&&writing&&!status){
        memmove(os->arguments,path,strlen(path)+1);
        os->command="/bin/ranlib";os->monitor->m->refresh=7;
    }
    return status;
undo:
    if(writing&&dest)vol->unlink(exists?TEMP:path,0);
bad:
    puts80("ar: invalid archive, member or destination");return 1;
usage:
    puts80("usage: ar [-]r|q|d|t|p|x[cv] archive [files]");return 2;
}
