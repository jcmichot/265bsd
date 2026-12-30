/* V7 sed1.c adapter. The file reader consumes one block at a time.
 * Foreground pipes use the same staged input format as more and awk. */
#include "sed.h"
/* Transient command scratch, also used by PCC while it is active. */
#define genbuf ((char*)0x7100)
static char holdsp[LBSIZE+1],ibuf[512];
static char *braslist[NBRA],*braelist[NBRA],*loc1,*loc2,*locs;
static char *spend,*hspend;
#define lbend (linebuf+LBSIZE)
#define hend (holdsp+LBSIZE)
#define lcomend (genbuf+71)
static Rep *abuf[ABUFSIZE],**aptr;
static u8 consoleInput,sflag,jflag,delflag,dolflag,nextFile,activeFile;
static u16 at,end,ino;
static u32 lnum,off,total;
static char bad;
#define badp (&bad)
#define putc(c,f) os->put(c)
static void putsLine(char *s){os->print(s);os->put(10);}
static int match(char *,int);
static int advance(char *,char *);
static void dosub(char *);
static char *place(char *,char *,char *);
static void command(Rep *);
static void arout(void);
#include "../re/compare.h"
static void writeLine(u16 dst){
    u16 n=spend-linebuf;
    *spend=10;
    if(vol->write(dst,vol->size(dst),linebuf,n+1)!=n+1)die("write failed");
    *spend=0;
}
static u8 refill(void){
    char *name;
    u16 n;
    while(off==total){
        if(nextFile>=(fileCount?fileCount:1))return 0;
        name=fileCount?files[nextFile]:0;
        nextFile++;off=0;ino=0;
        if(!name||!strcmp(name,"-")){
            if(!*os->input)die("file or pipe required");
            total=*os->length;
        }else{
            ino=vol->find(name);
            if(!ino)die("cannot open input");
            total=vol->size(ino);
        }
        activeFile++;
    }
    n=total-off>512?512:total-off;
    if(ino){
        if(vol->read(ino,off,ibuf,n)!=n)die("read error");
    }else if(total<=768||!off){
        if(total>768)n=256;
        memcpy(ibuf,*os->input+(u16)off,n);
    }else if(!os->block(1,*os->swapBase+(*os->input==(u8*)0xa00?64:159)+((off-256)>>9),ibuf))
        die("pipe read");
    off+=n;at=0;end=n;
    return 1;
}
static char *gline(char *addr){
    char c;
    u8 f;
    if(consoleInput){
        char *start=addr;
        if(dolflag)return badp;
        for(;;){
            c=os->getkey();
            if(c==3)longjmp(errors,1);
            if(c==4){
                if(addr==start)return badp;
                dolflag=1;break;
            }
            if(c==13||c==10)break;
            if(c==8||c==127){if(addr!=start)addr--;continue;}
            if(addr==lbend)die("pattern space full");
            *addr++=c;
        }
        lnum++;sflag=0;*addr=0;
        return addr;
    }
    if(at==end&&!refill())return badp;
    f=activeFile;
#ifdef __llvm__
    /* Keep the input cursor local until a newline or a refill. */
    do {
        char *cursor=ibuf+at,*limit=ibuf+end;
        do {
            c=*cursor++;
            if(c==10)break;
            if(c){
                if(addr==lbend)die("pattern space full");
                *addr++=c;
            }
        }while(cursor!=limit);
        at=cursor-ibuf;
    }while(c!=10 && refill() && f==activeFile);
#else
    for(;;){
        c=ibuf[at++];
        if(c==10)break;
        if(c){
            if(addr==lbend)die("pattern space full");
            *addr++=c;
        }
        if(at==end&&(!refill()||f!=activeFile))break;
    }
#endif
    dolflag=at==end&&!refill();
    lnum++;sflag=0;*addr=0;
    return addr;
}
static void arout(void){
    Rep **q;
    u16 src,n,i;
    u32 start,size;
    for(q=abuf;q<aptr;q++){
        if((*q)->command==ACOM)putsLine((*q)->re1);
        else if((src=vol->find((*q)->re1))!=0){
            size=vol->size(src);
            for(start=0;start<size;start+=n){
                n=size-start>512?512:size-start;
                if(vol->read(src,start,genbuf,n)!=n)die("r read failed");
                for(i=0;i<n;i++)os->put(genbuf[i]);
            }
        }
    }
    aptr=abuf;
}
