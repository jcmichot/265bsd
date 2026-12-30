/* Pilote et préprocesseur. Les passes partagent le texte de $0a00 à $0fff.
 * Les appels à d'autres programmes ne reviennent pas dans cet overlay. */
#ifdef __PCC65__
#include "../pcc/target.h"
#else
#include "../pcc65/target.h"
#endif
#ifndef PCC_DRIVER
#define USE_PCC 0
#endif
#ifdef __PCC65__
#include <string.h>
#endif
#include <ctype.h>
#include <setjmp.h>
#ifdef PCC_DRIVER
#define USE_PCC 1
/* Les lignes source sont lues au fil de l'eau. Le texte expansé passe
 * par une banque distincte entre les trois overlays sur RAMWorks. */
static char *text65;
#define TEXT text65
/* Each call retains only its inode and offset. A nested include
 * can reuse the parent's input line once its name has been saved. */
#define input65 ((char*)0xa00)
#define INCLUDE_SIZE 64
#define includes65 ((char*)0xc00)
static u16 buffered;
/* Bit mask handed to the native type and frame passes. */
#define EXT (*(u8*)0x75ba)
#define LOCALCOUNT (*(u8*)0x75bb)
#else
#define TEXT ((char*)0xa00)
static char files[4][1536];
#endif
#define EQ(a,b) (!strcmp(a,b))
typedef struct {char name[20],value[60];} Macro;
#ifdef PCC_DRIVER
#define NDEFS 128
typedef struct {char *name,*value,*params;} SmallMacro;
#define defs ((SmallMacro*)0x7100)
#else
#define NDEFS 24
static Macro defs[NDEFS];
#endif
#ifndef PCC_DRIVER
static char path[64];
#endif
#ifdef __PCC65__
/* Last 512 bytes are reserved for the source stream. */
#define outName ((char*)0xbc00)
#define driverArgs ((char*)0xbc40)
#else
static char outName[52],driverArgs[130];
#endif
static u8 count,comment;
static u16 usedText;
#ifdef __PCC65__
static int abortCC[JMP_WORDS];
#else
static jmp_buf abortCC;
#endif
static PROC die(msg)
char *msg;
{
    outs("cc: ");puts80(msg);longjmp(abortCC,1);
}
#ifdef PCC_DRIVER
#define PAGE_ERROR die
#ifdef __PCC65__
#include "../pcc/pages.h"
#else
#include "../pcc65/pages.h"
#endif
#endif
static PROC add(c)
char c;
{
#ifdef PCC_DRIVER
    if(usedText>=((u16)65534))die("source >65534");
    TEXT[buffered++]=c;
    usedText++;
    if(buffered==512){savePage(TEXT,512);buffered=0;}
#else
    if(usedText>=1534)die("preprocessed text >1534");
    TEXT[usedText++]=c;
#endif
}
static char *skip(s)
char *s;
{while(*s==' '||*s==9||*s==13)s++;return s;}
static char *endName(p)
char *p;
{while(*p=='_'||isalnum(*p))p++;return p;}
static u8 findMacro(s, n)
char *s;
u16 n;
{
    u8 i;
    for(i=0;i<count;i++)if(*defs[i].name==*s&&strlen(defs[i].name)==n&&!strncmp(s,defs[i].name,n))break;
    return i;
}
#ifdef PCC_DRIVER
#include "macros162.h"
#else
static PROC define(s)
char *s;
{
    char *e=endName(s),*v;
    u8 i=findMacro(s,e-s);
    if(e==s||e-s>=sizeof(defs[0].name)||*e=='('||i==NDEFS)die("macro limit");
    if(i==count)count++;
    memcpy(defs[i].name,s,e-s);defs[i].name[e-s]=0;
    v=skip(e);if(*v=='=')v++;
    if(strlen(v)>=sizeof(defs[0].value))die("macro value");
    strcpy(defs[i].value,*v?v:"1");
}
#endif
static PROC expand(s, depth)
char *s;
u8 depth;
{
    char *e,c;
    u8 i;
    if(depth>6)die("recursive macro");
    while(*s){
        if(comment){
            if(*s=='*'&&s[1]=='/'){s+=2;comment=0;}else s++;
        }else if(*s=='/'&&s[1]=='/')return;
        else if(*s=='/'&&s[1]=='*'){add(' ');comment=1;s+=2;}
        else if(*s=='"'||*s==39){
            c=*s++;add(c);
            while(*s&&*s!=c){if(*s=='\\'&&s[1])add(*s++);add(*s++);}
            if(!*s)die("open quote");
            add(*s++);
        }else if(*s=='_'||isalpha(*s)){
            e=endName(s);i=findMacro(s,e-s);
#ifdef PCC_DRIVER
            if(i<count&&defs[i].params){
                if(*skip(e)=='('){s=invoke(i,skip(e),depth);continue;}
                i=count;
            }
#endif
            if(i<count)expand(defs[i].value,depth+1);
            else {
#ifdef PCC_DRIVER
#ifndef __PCC65__
                if(e-s>11)EXT|=1;
                if(*s=='t'&&e-s==7&&!strncmp(s,"typedef",7))EXT|=1;
                if(*s=='e'&&e-s==4&&!strncmp(s,"enum",4))EXT|=1;
                if((*s=='s'&&e-s==6&&!strncmp(s,"struct",6))||
                   (*s=='u'&&e-s==5&&!strncmp(s,"union",5)))EXT|=2;
                if(LOCALCOUNT&&(*s=='i'||*s=='c'||*s=='u')&&++LOCALCOUNT==33)EXT|=4;
#endif
#endif
                while(s<e)add(*s++);
            }
            s=e;
        }else {
#ifdef PCC_DRIVER
#ifndef __PCC65__
            if(*s=='[')EXT|=4;
            if(*s=='{')LOCALCOUNT=1;
            if(*s=='}')LOCALCOUNT=0;
            if(LOCALCOUNT&&*s==','&&++LOCALCOUNT==33)EXT|=4;
#endif
#endif
            add(*s++);
        }
    }
}
static PROC source(name, depth)
char *name;
u8 depth;
{
    char *s,*next,*p,*e,quote;
    u16 ino,n;
#ifdef PCC_DRIVER
    u16 offset=0,total;
#ifndef __PCC65__
    u16 limit=0;
#endif
    char *path,*dir;
#endif
    u8 level=0,disabled=0,seenElse=0,yes;
#ifdef PCC_DRIVER
#ifdef __PCC65__
    /* Keep include state off page one. The disk firmware and the V7
     * lookup routines need the same hardware stack as the caller. */
    u16 *ctx;
    while(1){
#endif
    if(depth>=8)die("include depth");
    path=includes65+INCLUDE_SIZE*depth;
#else
    if(depth>=4)die("include depth");
#endif
    ino=vol->find(name);
#ifdef PCC_DRIVER
    if(!ino||!(vol->mode(ino)&REGULAR)||vol->size(ino)>((u16)65534))die(name);
    total=vol->size(ino);
    while(offset<total){
#ifndef __PCC65__
        /* Consume complete lines from one shared I/O buffer. A line
         * crossing the boundary is read again starting at its first byte. */
        if(offset<limit){
            next=strchr(s,10);
            if(next||limit==total)goto ready;
        }
#endif
        n=total-offset;if(n>511)n=511;
        s=input65;
        if(vol->read(ino,offset,s,n)!=n)die("read");
        s[n]=0;next=strchr(s,10);
#ifndef __PCC65__
        limit=offset+n;
ready:
        if(next){*next++=0;offset+=next-s;}
        else{offset=limit;if(offset!=total)die("line >510");}
#else
        if(next){*next=0;offset+=(next-s)+1;}
        else{offset+=n;if(offset!=total)die("line >510");}
        next=s;
#endif
#else
    if(!ino||!(vol->mode(ino)&REGULAR)||vol->size(ino)>1534)die("input");
    n=vol->size(ino);
    if(depth&&n>1024)die("include >1024");
    s=depth?files[depth]:files[0];
    if(vol->read(ino,0,s,n)!=n)die("read");
    s[n]=0;
    while(*s){
        next=strchr(s,10);if(next)*next++=0;else next=s+strlen(s);
#endif
        p=skip(s);
        if(!comment&&*p=='#'){
            p=skip(p+1);e=endName(p);
            if(*e)*e++=0;
            e=skip(e);
#ifdef PCC_DRIVER
            if(EQ(p,"if")){
                if(level==7)die("if depth");
                yes=guard(e);
                disabled=(disabled<<1)|!yes;seenElse<<=1;level++;
                s=next;continue;
            }
#endif
            if(EQ(p,"ifdef")||EQ(p,"ifndef")){
                if(level==7)die("if depth");
                yes=findMacro(e,endName(e)-e)<count;
                if(EQ(p,"ifndef"))yes=!yes;
                disabled=(disabled<<1)|!yes;seenElse<<=1;level++;
                s=next;continue;
            }
            if(EQ(p,"endif")){
                if(!level)die("endif");
                level--;disabled>>=1;seenElse>>=1;
                s=next;continue;
            }
            if(EQ(p,"else")){
                if(!level||(seenElse&1))die("else");
                disabled^=1;seenElse|=1;
            }else if(!disabled){
                if(EQ(p,"define"))define(e);
                else if(EQ(p,"undef")){
                    yes=findMacro(e,endName(e)-e);
                    if(yes<count){
                        count--;
#ifdef PCC_DRIVER
                        if(yes!=count){
                            defs[yes].name=defs[count].name;
                            defs[yes].value=defs[count].value;
                            defs[yes].params=defs[count].params;
                        }
#else
                        if(yes!=count)defs[yes]=defs[count];
#endif
                    }
                }else if(EQ(p,"include")){
                    quote=*e++;if(quote!='<'&&quote!='"')die("include");
                    p=strchr(e,quote=='<'?'>':'"');if(!p||p-e>34)die("header name");
                    *p=0;
                    strcpy(path,quote=='<'?"/usr/include/":"");
#ifdef PCC_DRIVER
                    dir=strrchr(name,'/');
                    if(quote=='"'&&*e!='/'&&dir){
                        n=dir-name+1;
                        if(n+strlen(e)>=INCLUDE_SIZE)die("include path");
                        memcpy(path,name,n);path[n]=0;
                    }
#endif
                    strcat(path,e);
#ifdef __PCC65__
                    ctx=(u16*)0xe00+depth*8;
                    ctx[0]=(u16)name;ctx[1]=offset;
                    ctx[2]=level;ctx[3]=disabled;ctx[4]=seenElse;
                    name=path;depth++;offset=0;
                    level=0;disabled=0;seenElse=0;
                    break;
#else
                    source(path,depth+1);
#ifdef PCC_DRIVER
                    limit=0; /* child used input65 */
#endif
#endif
                }else die("directive");
            }
        }else if(!disabled){expand(s,0);add(10);}
        s=next;
    }
#ifdef __PCC65__
    /* The parent has consumed at least its include line. A zero
     * offset with a nonempty file therefore means descent. Reopen
     * the parent by name to keep the overlay under 7680 bytes. */
    if(!offset&&total)continue;
    if(level)die("missing endif");
    if(!depth)return;
    depth--;
    ctx=(u16*)0xe00+depth*8;
    name=(char*)ctx[0];offset=ctx[1];
    level=ctx[2];disabled=ctx[3];seenElse=ctx[4];
    }
#else
    if(level)die("missing endif");
#endif
}
static PROC chain(command, args)
char *command;
char *args;
{
    strcpy(os->arguments,args);os->command=command;os->monitor->m->refresh=7;
}
int program(argc, argv)
int argc;
char **argv;
{
    char *file=0,*dest=0,*dot;
    u8 i,mode='n';
#ifdef PCC_DRIVER
#ifndef __PCC65__
    /* Keep help text out of the resident driver. */
    if(argc==2 && EQ(argv[1],"-help") && !strstr(argv[0],"cpp")){
        chain("/lib/ccmode",":usage");
        return 0;
    }
    /* Most K&R invocations never load the option translator. X80 split
     * the input line in place, so restore all argument boundaries first. */
    for(i=1;i<argc;i++){
        if(argv[i][0]!='-')continue;
        if(EQ(argv[i],"-o")){i++;continue;}
        if(EQ(argv[i],"-kr"))continue;
        if((!EQ(argv[i],"-b")&&strchr("akmsVxXb",argv[i][1]))||EQ(argv[i],"-overlay")){
            for(i=2;i<argc;i++)argv[i-1][strlen(argv[i-1])]=' ';
            os->command="/lib/ccmode";os->monitor->m->refresh=7;
            return 0;
        }
    }
    LOCALCOUNT=EXT=0;
    STORE->raw=0;
#endif
    STORE->ino=0;STORE->count=0;
    *(u16*)0x75c0=0; /* discard any interrupted initializer continuation */
    STORE->ram=*os->banks>15?240:(*os->banks-1)*16;
    if(setjmp(abortCC)){freePages();return 1;}
#else
    if(setjmp(abortCC))return 1;
#endif
    if(strstr(argv[0],"cpp"))mode='E';
    for(i=1;i<argc;i++){
        char *a=argv[i];
        if(EQ(a,"-o")&&i+1<argc)dest=argv[++i];
#if defined(PCC_DRIVER) && !defined(__PCC65__)
        else if(EQ(a,"-kr"))continue;
#endif
        else if(!strncmp(a,"-D",2))define(a+2);
        else if(USE_PCC&&EQ(a,"-32"))mode='3';
#if defined(PCC_DRIVER) && !defined(__PCC65__)
        else if(EQ(a,"-O0"))STORE->raw=1;
        else if(EQ(a,"-O"))STORE->raw=0;
#else
        else if(EQ(a,"-O"))continue;
#endif
        else if(a[0]=='-'&&a[1]&&!a[2]&&strchr("bScE",a[1]))mode=a[1];
        else if(!file)file=a;
        else if((mode=='n'||mode=='3')&&strlen(driverArgs)+strlen(a)<90){strcat(driverArgs," ");strcat(driverArgs,a);}
        else die("one C file");
    }
    if(USE_PCC&&mode=='b')die("native only");
    if(!file||strlen(file)>47||(dest&&strlen(dest)>47))die("cc [-32|-EScb] [-o out] file");
    dot=strrchr(file,'.');
    if(dot&&(EQ(dot,".o")||EQ(dot,".a"))&&(mode=='n'||mode=='3')){
#ifdef __PCC65__
        /* No input line is live when the driver invokes ld. */
        char *cmd=input65;
#else
        char cmd[150];
#endif
        if(strlen(file)+strlen(driverArgs)+(dest?strlen(dest):5)>130)die("arguments");
        strcpy(cmd,"-o ");strcat(cmd,dest?dest:"a.out");strcat(cmd," ");strcat(cmd,file);strcat(cmd,driverArgs);
        if(USE_PCC){
            if(strlen(cmd)>122)die("arguments");
            /* crt0 must occupy the first bytes of the image. */
            strcpy(cmd,"/lib/crt0.o ");strcat(cmd,file);strcat(cmd,driverArgs);
            strcat(cmd," -lc -o ");strcat(cmd,dest?dest:"a.out");
        }
        chain(mode=='3'?"/bin/ld32":"/bin/ld",cmd);return 0;
    }
    if(*driverArgs)die("compile separately");
    if(!dest&&(mode=='S'||mode=='c')){
        dot=strrchr(file,'/');strcpy(outName,dot?dot+1:file);
        dot=strrchr(outName,'.');if(dot)*dot=0;
        strcat(outName,mode=='c'?".o":".s");dest=outName;
    }
    if(dest&&EQ(dest,file))die("same file");
    dot=strrchr(file,'.');if(dot&&EQ(dot,".s")&&mode=='c'){
        strcpy(driverArgs,"-o ");strcat(driverArgs,dest);strcat(driverArgs," ");strcat(driverArgs,file);
        chain("/bin/as",driverArgs);return 0;
    }
#ifdef PCC_DRIVER
    /* The definition must outlive a change of code bank. */
    strcpy(input65,"__PCC65__ 1");
    define(input65);
    text65=(char*)0xbdff;
    source(file,0);if(comment)die("open comment");
    TEXT[buffered]=0;
    memset(TEXT+buffered,0,512-buffered);
    savePage(TEXT,STORE->count==127&&!STORE->ram?buffered+1:512);
    STORE->treeStart=STORE->count;
    if(mode=='E'){
        u16 outputNode=0,n;
        if(dest&&vol->find(dest))die("output exists");
        for(i=0;i<STORE->count;i++){
            sourceBlock(i,TEXT);
            n=i+1==STORE->count?buffered:512;
            TEXT[n]=0;
            if(!dest)outs(TEXT);
            else if(!i){outputNode=os->save(dest,TEXT,n,0);if(!outputNode)die("output");}
            else if(n&&vol->write(outputNode,((u16)512)*i,TEXT,n)!=n)die("output full");
        }
        freePages();return 0;
    }
#else
    source(file,0);if(comment)die("open comment");TEXT[usedText]=0;
    if(mode=='E'){
        if(!dest)outs(TEXT);
        else if(vol->find(dest)||!os->save(dest,TEXT,usedText,0))die("output");
        return 0;
    }
#endif
    memcpy((char*)0x7100,USE_PCC?"PCC!":"CPP!",4);
    driverArgs[0]=mode;driverArgs[1]=' ';strcpy(driverArgs+2,dest?dest:"a.out");
#ifdef PCC_DRIVER
#ifdef __PCC65__
    /* Bootstrap driver keeps its own text compact. Each pass already
     * has an identity path for ordinary translation units. */
    if(findMacro("__PCC_CORE",10)==count){
        EXT=7;
        chain("/bin/pcctypes",driverArgs);
        return 0;
    }
#else
    if(EXT&&findMacro("__PCC_CORE",10)==count){chain(EXT&1?"/bin/pcctypes":EXT&2?"/bin/pccrec":"/bin/pccframe",driverArgs);return 0;}
#endif
#endif
    chain(USE_PCC?"/bin/pcc1":"/bin/cc1",driverArgs);return 0;
}
