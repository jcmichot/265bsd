/* Real host files emulate V7 inode read/write calls. The actual BSD
 * faralloc.h is compiled by the passes, with a single AUX bank so
 * page65 uses its V7 fallback. No 65C02 execution is simulated here. */
#include "lib.h"
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#define MAXFILES 128
static char paths[MAXFILES][512];
static unsigned int count;
static u8 banks=1;
static MockMonitor monitor;
static const char *path_for(const char *path,char *buf)
{
    const char *root=getenv("F77_MOCK_ROOT");
    if(root&&!strncmp(path,"/tmp/f7",7)){
        if(strlen(root)+strlen(path+4)>=512)return 0;
        strcpy(buf,root);strcat(buf,path+4);return buf;
    }
    return path;
}
static u16 find(const char *path)
{
    char buf[512];unsigned int i;
    struct stat st;
    path=path_for(path,buf);
    if(!path||stat(path,&st)||!S_ISREG(st.st_mode)||strlen(path)>=512)return 0;
    for(i=1;i<=count;i++)if(!strcmp(paths[i],path))return i;
    if(count+1==MAXFILES)return 0;
    strcpy(paths[++count],path);return count;
}
static unsigned long size(u16 id)
{
    struct stat st;
    if(!id||id>count||stat(paths[id],&st))return 0;
    return (unsigned long)st.st_size;
}
static unsigned int mode(u16 id){return id&&id<=count?REGULAR:0;}
static unsigned int read_at(u16 id,unsigned long at,void *buf,unsigned int n)
{
    FILE *f;unsigned int got=0;
    if(!id||id>count||!(f=fopen(paths[id],"rb")))return 0;
    if(!fseek(f,(long)at,SEEK_SET))got=fread(buf,1,n,f);
    fclose(f);return got;
}
static unsigned int write_at(u16 id,unsigned long at,const void *buf,unsigned int n)
{
    FILE *f;unsigned int got=0;
    if(!id||id>count||!(f=fopen(paths[id],"r+b")))return 0;
    if(!fseek(f,(long)at,SEEK_SET))got=fwrite(buf,1,n,f);
    if(fclose(f))return 0;
    return got;
}
static u16 create(const char *path,int unused)
{
    FILE *f;char buf[512];
    (void)unused;
    path=path_for(path,buf);if(!path)return 0;
    f=fopen(path,"wbx");if(!f)return 0;
    if(fclose(f))return 0;
    return find(path);
}
static int remove_file(const char *path,int unused)
{
    char buf[512];(void)unused;
    path=path_for(path,buf);return path?unlink(path):-1;
}
static u16 save(char *path,const void *buf,unsigned int n,int unused)
{
    u16 id=create(path,unused);
    return id&&write_at(id,0,buf,n)==n?id:0;
}
static void aux(u8 op,u8 bank,u8 page,void *buf)
{
    (void)op;(void)bank;(void)page;(void)buf;abort();
}
static MockVolume volume={find,size,mode,read_at,write_at,create,remove_file};
static MockVolume *vptr=&volume;
static int hardlink(char *from,char *to)
{
    char a[512],b[512];
    const char *src=path_for(from,a),*dst=path_for(to,b);
    return src&&dst&&link(src,dst)==0;
}
static MockOs system_api={&vptr,save,&banks,&monitor,aux,hardlink};
MockOs *os=&system_api;
void puts80(const char *s){puts(s);}
int main(int argc,char **argv){return program(argc,argv);}
