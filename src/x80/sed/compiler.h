/* Research Unix V7 sed0.c, adapted to the 265BSD VFS and cc65.
 * See contrib/v7/sed and LICENSE-Caldera.txt. */
#include "sed.h"
typedef struct { char asc[9]; Rep *chain,*address; } Label;
static Label ltab[LABSIZE],*lab,*labend;
#define labtab ltab
static Rep *rep,*ptrend,**cmpend[DEPTH];
static char *lastre,*cp,*reend,seof;
static char bad;
#define badp (&bad)
static u8 gflag,numbra,nlno;
static int depth;
static char *compile(char *),*address(char *),*copytext(char *);
static char *compsub(char *),*ycomp(char *);
static Label *search(Label *);
#define CGMES "command garbled"
#define TMMES "script space exhausted"
#define LTL "label too long"
#define AD0MES "unexpected address"
#define AD1MES "unexpected range"

static char *expr;
static u16 script,at,end;
u16 runner,readfn;
static u32 scriptPos;
static char block[256];
static char *skip(char *s){while(*s==' '||*s==9)s++;return s;}
static int getbyte(void){
    if(expr)return *expr?*expr++:-1;
    if(at==end){
        if(scriptPos>=vol->size(script))return -1;
        end=vol->read(script,scriptPos,block,sizeof(block));
        if(!end||end>sizeof(block))die("script read");
        scriptPos+=end;at=0;
    }
    return block[at++];
}
/* Keep escaped newlines inside a single V7 script instruction. */
static int rline(char *s){
    int c;
    u16 i=0;
    u8 escaped=0;
    while((c=getbyte())>=0){
        if(c==13)continue;
        if(!escaped&&c==10)break;
        if(!c||c>127||i==LBSIZE)die("bad script line");
        s[i++]=c;
        escaped=!escaped&&c==92;
    }
    if(escaped)die(CGMES);
    s[i]=0;return c<0&&!i?-1:0;
}
static u16 outputFile(char *name){
    u16 ino=vol->find(name);
    Rep *p;
    if(ino)for(p=ptrspace;p<rep;p++)if(p->fcode==ino)return ino;
    ino=os->save(name,linebuf,0,0);
    if(!ino)die("cannot create output");
    return ino;
}
