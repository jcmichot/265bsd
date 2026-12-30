/* Native streaming PCC passes. Only one input window, one output
 * window and one metadata page are mapped in the X80 scratch area.
 * The parser owns $7100 again after the last pass. */
#include "../pcc65/target.h"
#define pos sourcePos
#define emit emitString
#define flush flushText
#define number decimal65
#define count tableCount
#define token nextToken
#include <string.h>
#include <ctype.h>
#include <setjmp.h>
#define PROC void
#define PASS_ONE
#define EXT (*(u8*)(PCC_STATE+0x4bau))
#define INPUT ((char*)PCC_WORK)
#define OUTPUT ((char*)(PCC_WORK+0x200u))
#define DATA65 ((char*)(PCC_WORK+0x400u))
#define MATCH(s) (!strcmp(tok,s))
#define PAGE_ERROR fail
static jmp_buf abortPass;
static void fail(char *why){
    outs("pcc: ");puts80(why);longjmp(abortPass,1);
}
#include "../pcc65/pages.h"
/* Use the 0.27.13 shared bank allocator; the input spool is frozen. */
#include "faralloc.h"

static u16 pos,start,total,filled,outFile;
static Store65 tableStore;
static u8 frameDirectory[240];
static u8 inputPage=255,tablePage=255,touched,pageCount;
static char tok[34];
static u8 ident,quoted;
#define TEMP "/tmp/.pca.txt"
#define TABLE "/tmp/.pca.tab"
static u16 scratch(char *name){
    u16 ino;
    if(vol->find(name))fail("scratch busy");
    ino=vol->create(name,0);
    if(!ino)fail("scratch create");
    return ino;
}
static char at(u16 n){
    if(n==65535u||n/512>=STORE->count)return 0;
    if(inputPage!=n/512){
        inputPage=n/512;
        sourceBlock(inputPage,INPUT);
    }
    if(n&256)return INPUT[256+(u8)n];
    return INPUT[(u8)n];
}
static void flush(void){
    if(!outFile)outFile=scratch(TEMP);
    if(vol->write(outFile,total-filled,OUTPUT,filled)!=filled)fail("pass output");
    filled=0;
}
static void put(char c){
    if(total>=65534u)fail("expanded source");
    OUTPUT[filled++]=c;++total;
    if(filled==512)flush();
}
static void emit(const char *s){while(*s)put(*s++);}
static void number(u16 n){char b[7];utoa(n,b,10);emit(b);}
static void copy(u16 a,u16 end){while(a<end)put(at(a++));}
static void token(void){
    char c,q;
    u8 n=0;
    while(isspace(c=at(pos)))++pos;
    start=pos;quoted=0;ident=0;
    if(!c){*tok=0;return;}
    ++pos;
    if(c=='"'||c==39){
        quoted=1;q=c;
        while((c=at(pos++))!=q){
            if(!c)fail("quote");
            if(c==92)++pos;
        }
        tok[0]=q;tok[1]=0;return;
    }
    ident=isalpha(c)||c=='_';
    if(ident||isdigit(c)){
        do{
            if(n>=31)fail("identifier >31");
            tok[n++]=c;c=at(pos);
            if(!isalnum(c)&&c!='_')break;
            ++pos;
        }while(1);
    }else tok[n++]=c;
    tok[n]=0;
}
static char peek(void){
    u16 i=pos;
    while(isspace(at(i)))++i;
    return at(i);
}
static void need(char *s){token();if(!MATCH(s))fail("declaration");}

/* Hash chains use one-based indices. A page is initialized on first
 * use. Allocate down from the last free AUX page, spilling the tail
 * to a private, contiguous V7 file when the source fills RAMWorks. */
typedef struct {
    char name[12],value[12];
    u16 next,offset,size;
    u8 owner,kind;
} Entry;
#define HEAD ((u16*)PCC_STATE)
static u16 count;
/* During layout a duplicate member can only belong to this tag.
 * Avoid reading older pages just to reject hash collisions. */
static u16 firstMember;
static void transfer(u8 op,u8 p){
    page65(&tableStore,op,p,DATA65);
}
static Entry *entry(u16 i){
    u8 p=(i-1)/16;
    if(p!=tablePage){
        if(touched)transfer(2,tablePage);
        if(p<pageCount)transfer(1,p);
        else {++pageCount;memset(DATA65,0,512);}
        touched=0;tablePage=p;
    }
    return ((Entry*)DATA65)+((i-1)&15);
}
static Entry *find(char *name,u8 owner,u8 create){
    u8 h=owner;
    u16 i;
    char *p=name;
    Entry *e;
    while(*p)h=h*13+*p++;
    h&=127;
    if(!create){
        for(i=HEAD[h];i && i>=firstMember;i=e->next){
            e=entry(i);
            if(e->owner==owner&&!strcmp(e->name,name))return e;
        }
        return 0;
    }
    if((count>>4)>=tableStore.limit||strlen(name)>11)fail("type arena exhausted");
    e=entry(++count);touched=1;
    strcpy(e->name,name);e->owner=owner;
    e->next=HEAD[h];HEAD[h]=count;
    return e;
}
static void run(void);
int program(int argc,char **argv){
    u16 i,n;
    if(argc!=3||memcmp((void*)PCC_STATE,"PCC!",4))return 1;
    if(setjmp(abortPass)){
        close65(&tableStore);
        if(outFile)vol->unlink(TEMP,0);
        freePages();return 1;
    }
    memset(HEAD,0,256);
    /* Source pages occupy a dense prefix. Start immediately after that
     * prefix, not at a new bank; never reassign an active source frame.
     * V7 has a 65535-byte file limit: 127 complete disk pages. */
    farinit(1);
    nextFrame=STORE->count<STORE->ram?STORE->count:STORE->ram;
    endFrame=STORE->ram;
    n=(u16)(endFrame-nextFrame)+127;
    if(n>255)n=255;
    faropen(&tableStore,TABLE,frameDirectory,n);
    run();
    close65(&tableStore);
    if(total){
        put(0);if(filled)flush();
        freePages();STORE->count=0;
        for(i=0;i<total;i+=512){
            n=total-i;if(n>512)n=512;
            if(vol->read(outFile,i,OUTPUT,n)!=n)fail("pass read");
            if(n<512)memset(OUTPUT+n,0,512-n);
            savePage(OUTPUT,STORE->count==127&&!STORE->ram?n:512);
            if(total-i<=512)break;
        }
        STORE->treeStart=STORE->count;
        vol->unlink(TEMP,0);
    }
    memcpy(HEAD,"PCC!",4);
    os->arguments[1]=' ';
    os->command=EXT&2?"/lib/pcarec":EXT&4?"/lib/pcaframe":STORE->ram>=16?"/lib/pcasig":STORE->count>=8?"/lib/pca16":"/lib/pca1";
    os->monitor->m->refresh=7;
    return 0;
}
