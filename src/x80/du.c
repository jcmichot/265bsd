/* Adaptation de Research Unix V7 usr/src/cmd/du.c, conserve dans contrib/v7.
 * Copyright (C) Caldera International Inc. 2001-2002. All rights reserved.
 * Voir LICENSE-Caldera.txt. L'arborescence est parcourue par numero d'inode
 * sans changer le cwd du shell. Un bit par inode remplace ml[1000]. */
#include "lib.h"
#define EQ(a,b) (!strcmp(a,b))
#define ML 32768u
#define DIRSIZ 14
#define BSIZE 512
#define BSHIFT 9
#define W(p) (*(u16*)(p))
static char path[256];
static u8 Aflag,Sflag,status,ml[ML/8],Statb[64];
static u16 parents[24];
static struct {u16 ino;char name[DIRSIZ+1];} dentry;
static void warning(const char *msg){
    outs("du: ");outs(path);outs(": ");puts80(msg);status=1;
}
static void report(u32 blocks){
    dec80(blocks,1);putchar(' ');puts80(path);
}
static u32 descend(u16 ino,u8 level){
    u16 offset,i,endofname;
    u32 blocks,dirsize;
    u8 ok,bit;
    if(!ino||ino>=ML){warning("not found or not V7");return 0;}
    if(ino>16384)vol->mode(ino);
    *os->drive=ino>16384?128:0;
    ok=os->getinode(LOCALINO(ino),Statb,0);
    *os->drive=0;
    if(!ok||!W(Statb)){warning("cannot stat");return 0;}
    dirsize=vol->size(ino);
    blocks=(dirsize+BSIZE-1)>>BSHIFT;
    if((W(Statb)&0170000)!=DIR){
        if(W(Statb+2)>1){
            bit=1<<(ino&7);
            if(ml[ino>>3]&bit)return 0;
            ml[ino>>3]|=bit;
        }
        if(Aflag)report(blocks);
        return blocks;
    }
    if(level>=24||dirsize>65520UL){warning("directory limit");return 0;}
    for(i=0;i<level;i++)if(parents[i]==ino){warning("directory loop");return 0;}
    parents[level]=ino;
    endofname=strlen(path);
    for(offset=0;offset<dirsize;offset+=16){
        if(!(offset&255))os->yieldCPU();
        if(vol->read(ino,offset,&dentry,16)!=16){warning("read error");break;}
        dentry.name[DIRSIZ]=0;
        if(!dentry.ino||EQ(dentry.name,".")||EQ(dentry.name,".."))continue;
        if(dentry.ino>8192||!*dentry.name||strchr(dentry.name,'/')){
            warning("bad directory entry");continue;
        }
        if(endofname+1+strlen(dentry.name)>=sizeof(path)){warning("path too long");continue;}
        if(endofname&&path[endofname-1]!='/')strcat(path,"/");
        strcat(path,dentry.name);
        blocks+=descend(CHILDINO(ino,dentry.ino),level+1);
        path[endofname]=0;
    }
    if(!Sflag)report(blocks);
    return blocks;
}
int program(int argc,char **argv){
    int i=1;
    u8 Noarg;
    u32 blocks;
    if(argc>1){
        if(EQ(argv[i],"-s")){i++;Sflag++;}
        else if(EQ(argv[i],"-a")){i++;Aflag++;}
        else if(*argv[i]=='-'){puts80("usage: du [-a|-s] [path ...]");return 2;}
    }
    Noarg=i==argc;
    do{
        strcpy(path,Noarg?".":argv[i]);
        blocks=descend(vol->find(path),0);
        if(Sflag&&!status)report(blocks);
    }while(++i<argc);
    return status;
}
