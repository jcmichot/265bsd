/* Foreground X80 pass for the canonical output of c2. Carry small
 * inputs in MAIN, stream larger files, and chain to as unless -S. */
#include "lib.h"
#include <string.h>
#include <setjmp.h>

#define INPUT "/tmp/.ca.s"
#define TEMP "/tmp/.c2.s"
#define WINDOW ((char *)0x7100)   /* old IR, 2 blocks plus NUL */
#define BLOCK ((char *)0x0a00)
#define SHORT ((char *)0x0f00)
#define LENGTH (*(u8 *)0x7500)
static char *cur,*outPath;
static u16 src,dst,used;
static u32 readAt,written;
static jmp_buf abortC2;

static void flushC2(void)
{
    if(!used)return;
    if(!dst){
        if(vol->find(outPath))longjmp(abortC2,1);
        dst=os->save(outPath,BLOCK,used,0);
        if(!dst)longjmp(abortC2,1);
    }else if(vol->write(dst,written,BLOCK,used)!=used)longjmp(abortC2,1);
    written+=used;
    used=0;
}

static void emitC2(char *s,u16 n)
{
    u16 bytes;
    while(n){
        bytes=512-used;
        if(bytes>n)bytes=n;
        memcpy(BLOCK+used,s,bytes);
        used+=bytes;
        if(used==512)flushC2();
        s+=bytes;
        n-=bytes;
    }
}

static void out(char *s){emitC2(s,strlen(s));}
#include "flow.inc"

static void optimize(u8 small)
{
    char *end=WINDOW,*line;
    u16 n;
    u8 eof=small,continuation=0;
    if(small){
        memcpy(WINDOW,SHORT,LENGTH);
        end+=LENGTH;
    }
    cur=WINDOW;
    *end=0;
    for(;;){
        if(!eof&&end-cur<=512){
            n=end-cur;
            memmove(WINDOW,cur,n);
            cur=WINDOW;end=cur+n;
            n=vol->read(src,readAt,end,512);
            readAt+=n;end+=n;*end=0;
            if(n!=512){
                if(readAt!=vol->size(src))longjmp(abortC2,1);
                eof=1;
            }
        }
        if(cur==end)break;
        if(!continuation&&rewrite())continue;
        line=strchr(cur,'\n');
        continuation=line==0;
        if(line)line++;else line=end;
        emitC2(cur,line-cur);
        cur=line;
    }
}

int program(int argc,char **argv)
{
    u8 small,assembly,i;
    if(argc!=5||strcmp(argv[3],"-T"))return 2;
    assembly=!strcmp(argv[1],"-S");
    small=argv[4][0]==28&&!argv[4][1];
    if(!small&&(strcmp(argv[4],INPUT)||!(src=vol->find(INPUT))))return 2;
    outPath=assembly?argv[2]:TEMP;
    if(setjmp(abortC2)){
        if(dst)vol->unlink(outPath,0);
        if(src)vol->unlink(INPUT,0);
        puts80("c2b: assembly I/O error");
        return 1;
    }
    unreachable=0;barrier();
    optimize(small);
    if(!assembly&&!written&&used&&used<256){
        memcpy(SHORT,BLOCK,used);
        LENGTH=used;
        argv[4][0]=28;argv[4][1]=0;
    }else{
        flushC2();
        if(!assembly)strcpy(argv[4],TEMP);
    }
    if(src)vol->unlink(INPUT,0);
    if(!assembly){
        for(i=2;i<argc;i++)argv[i][-1]=' ';
        os->command="/bin/as";os->monitor->m->refresh=7;
    }
    return 0;
}
