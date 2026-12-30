/* A disposable X80 command. Exercise two interleaved arenas and the
 * transition between RAMWorks and V7 in the actual Apple II guest. */
#include "lib.h"
#include <setjmp.h>
static jmp_buf handler;
static void fault(const char *msg){
    outs("ARENA ERROR ");puts80(msg);longjmp(handler,1);
}
#define PAGE_ERROR fault
#include "fastalloc.h"
#include "farbytes.h"
/* Exercise the exact linker cache, including directory numbers above
 * 255. This is a storage test, independent of the output executable. */
#define MAXTEXT 32768UL
#define BLOCK 512u
#define die fault
typedef struct {u16 ino,at,base;Exec h;} Unit;
static Unit *units;
static Store65 table65;
#include "ldunits.h"
static FarBytes a,b;
static u8 indexA[160],indexB[96],buf[9];
static void check(u8 ok){if(!ok)fault("check");}
int program(int argc,char **argv){
    u16 mark,i;
    u32 pos;
    if(setjmp(handler)){endUnits();farend(&a);farend(&b);return 1;}
    fastinit();mark=fastmark();
    check(fastalloc(0)==0&&fastalloc(65535)==0);
    check(fastalloc(17)==(void*)mark);
    check(!fastrelease(mark+18)&&fastrelease(mark));
    check(fastalloc(17)==(void*)mark);
    farinit(1);
    farstart(&a,"/tmp/.fa",indexA,160);
    farstart(&b,"/tmp/.fb",indexB,96);
    check(farbytes(&a,81920UL)==0&&farbytes(&a,1)==FAR_NONE);
    check(farbytes(&b,49152UL)==0);
    check(!farwrite(&a,81919UL,buf,2)&&!farread(&b,FAR_NONE,buf,1));
    for(i=0;i<160;i++){
        pos=(u32)i*512;
        buf[0]=i;check(farwrite(&a,pos,buf,1));
        if(i<96){buf[0]=255-i;check(farwrite(&b,pos,buf,1));}
    }
    for(i=160;i;){
        --i;pos=(u32)i*512;
        check(farread(&a,pos,buf,1)&&buf[0]==i);
        if(i<96)check(farread(&b,pos,buf,1)&&buf[0]==255-i);
    }
    check(farwrite(&a,65533UL,"BOUNDARY",9));
    check(farread(&a,65533UL,buf,9)&&!strcmp((char*)buf,"BOUNDARY"));
    check(farrelease(&b,1000)&&farbytes(&b,23)==1000);
    check(!farrelease(&b,1024));
    outs("RAM PAGES ");dec80(a.store.ram+b.store.ram,1);putchar(10);
    farend(&a);farend(&b);
    check(!vol->find("/tmp/.fa")&&!vol->find("/tmp/.fb"));
    farinit(3);
    beginUnits();
    for(i=0;i<6000;i++){
        Unit *u=unitAt(i);
        u->ino=i;
        u->base=65535u-i;
        unitDirty=1;
    }
    for(i=6000;i;){
        Unit *u=unitAt(--i);
        check(u->ino==i&&u->base==65535u-i);
    }
    check(unitStore.pages==261);
    endUnits();
    check(!vol->find("/tmp/.ld.units"));
    puts80("ARENA PASS");
    return 0;
}
