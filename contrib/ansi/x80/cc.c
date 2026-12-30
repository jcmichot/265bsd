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
#define input65 ((char*)PCC_WORK)
#define INCLUDE_SIZE 64
#define includes65 ((char*)(PCC_WORK+0x200u))
static u16 buffered;
#define EXT (*(u8*)(PCC_STATE+0x4bau))
#define LOCALCOUNT (*(u8*)(PCC_STATE+0x4bbu))
#else
#define TEXT ((char*)PCC_WORK)
static char files[4][1536];
#endif
#define EQ(a,b) (!strcmp(a,b))
typedef struct {char name[20],value[60];} Macro;
#ifdef PCC_DRIVER
typedef struct {char *name,*value,*params;} SmallMacro;
#define NDEFS (0x4b0u/sizeof(SmallMacro))
#define defs ((SmallMacro*)PCC_STATE)
#else
#define NDEFS 24
static Macro defs[NDEFS];
#endif
#ifndef PCC_DRIVER
static char path[64];
#endif
#ifdef __PCC65__
/* Last 512 bytes are reserved for the source stream. */
#define outName ((char*)PCC_SOURCE)
#define driverArgs ((char*)(PCC_SOURCE+0x40u))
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
    for(i=0;i<count;i++)if(strlen(defs[i].name)==n&&!strncmp(s,defs[i].name,n))break;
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
#if !defined(PCC_DRIVER) || defined(__PCC65__)
        if(comment){
            if(*s=='*'&&s[1]=='/'){s+=2;comment=0;}else s++;
        }else if(*s=='/'&&s[1]=='/')return;
        else if(*s=='/'&&s[1]=='*'){add(' ');comment=1;s+=2;}
        else
#endif
        if(*s=='"'||*s==39){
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
#if defined(PCC_DRIVER) && !defined(__PCC65__)
/* Translation phases 1 and 2. Read one logical line into the existing
 * 512-byte scratch page; splice only after replacing trigraphs. */
static u16 logicalLine(u16 ino,u16 offset,u16 total)
{
    static const char keys[]="=/'()!<>-";
    char *start=input65,*p,*q,*end,*tri;
    u16 n,room;
    u8 newline;
    do{
        room=511-(start-input65);
        if(!room)die("logical line >511");
        n=total-offset;if(n>room)n=room;
        if(vol->read(ino,offset,start,n)!=n)die("read");
        start[n]=0;end=strchr(start,10);newline=end!=0;
        if(newline){*end=0;offset+=(end-start)+1;}
        else{offset+=n;if(offset!=total)die("logical line >511");end=start+n;}
        if(end>start&&end[-1]==13)*--end=0;
        p=q=start;
        while(*p){
            if(p[0]=='?'&&p[1]=='?'&&p[2]&&
               (tri=strchr(keys,p[2]))!=0){
                *q++="#\\^[]|{}~"[tri-keys];p+=3;
            }else *q++=*p++;
        }
        *q=0;
        if(!newline||q==input65||q[-1]!=92)break;
        start=q-1;*start=0;
    }while(offset<total);
    return offset;
}
/* Phase 3: comments are replaced before directive recognition, even in
 * skipped conditional groups. Quotes and escaped quote marks are opaque. */
static void stripComments(char *p)
{
    char *q=p,c,quote=0;
    while((c=*p)!=0){
        if(comment){
            if(c=='*'&&p[1]=='/'){comment=0;p+=2;}else ++p;
        }else if(quote){
            *q++=*p++;
            if(c==92&&*p)*q++=*p++;
            else if(c==quote)quote=0;
        }else if(c=='/'&&p[1]=='*'){
            comment=1;*q++=' ';p+=2;
        }else if(c=='/'&&p[1]=='/')break;
        else{
            if(c=='"'||c==39)quote=c;
            *q++=*p++;
        }
    }
    *q=0;
}
#endif
static PROC source(name, depth)
char *name;
u8 depth;
{
    char *s,*next,*p,*e,quote;
    u16 ino,n;
#ifdef PCC_DRIVER
    u16 offset=0,total;
    char *path,*dir;
#endif
    u8 level=0,disabled=0,seenElse=0,matched=0,yes;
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
        offset=logicalLine(ino,offset,total);
        s=input65;stripComments(s);
#else
        n=total-offset;if(n>511)n=511;
        s=input65;
        if(vol->read(ino,offset,s,n)!=n)die("read");
        s[n]=0;next=strchr(s,10);
        if(next){*next=0;offset+=(next-s)+1;}
        else{offset+=n;if(offset!=total)die("line >510");}
#endif
        next=s;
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
        if(*p=='#'
#if !defined(PCC_DRIVER) || defined(__PCC65__)
           &&!comment
#endif
           ){
            p=skip(p+1);e=endName(p);
            if(*e)*e++=0;
            e=skip(e);
#ifdef PCC_DRIVER
            if(EQ(p,"if")){
                if(level==7)die("if depth");
                yes=!disabled&&guard(e);
                disabled=(disabled<<1)|!yes;matched=(matched<<1)|yes;seenElse<<=1;level++;
                s=next;continue;
            }
#endif
            if(EQ(p,"ifdef")||EQ(p,"ifndef")){
                if(level==7)die("if depth");
                yes=findMacro(e,endName(e)-e)<count;
                if(EQ(p,"ifndef"))yes=!yes;
                yes=!disabled&&yes;
                disabled=(disabled<<1)|!yes;matched=(matched<<1)|yes;seenElse<<=1;level++;
                s=next;continue;
            }
            if(EQ(p,"endif")){
                if(!level)die("endif");
                level--;disabled>>=1;seenElse>>=1;matched>>=1;
                s=next;continue;
            }
            if(EQ(p,"elif")){
                if(!level||(seenElse&1))die("elif");
                yes=!(disabled>>1)&&!(matched&1)&&guard(e);
                disabled=(disabled&254)|!yes;matched|=yes;
            }else if(EQ(p,"else")){
                if(!level||(seenElse&1))die("else");
                yes=!(disabled>>1)&&!(matched&1);
                disabled=(disabled&254)|!yes;seenElse|=1;matched|=yes;
            }else if(!disabled){
                if(!*p||EQ(p,"pragma")){} /* null or unknown pragma */
                else if(EQ(p,"error"))die(e);
                else if(EQ(p,"define"))define(e);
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
                    strcpy(path,quote=='<'?"/usr/include/ansi/":"");
#ifdef PCC_DRIVER
                    dir=strrchr(name,'/');
                    if(quote=='"'&&*e!='/'&&dir){
                        n=dir-name+1;
                        if(n+strlen(e)>=INCLUDE_SIZE)die("include path");
                        memcpy(path,name,n);path[n]=0;
                    }
#endif
                    strcat(path,e);
                    if(quote=='<'&&!vol->find(path)){
                        strcpy(path,"/usr/include/");strcat(path,e);
                    }
#ifdef __PCC65__
                    ctx=(u16*)(PCC_WORK+0x400u)+depth*8;
                    ctx[0]=(u16)name;ctx[1]=offset;
                    ctx[2]=level;ctx[3]=disabled;ctx[4]=seenElse;ctx[5]=matched;
                    name=path;depth++;offset=0;
                    level=0;disabled=0;seenElse=0;matched=0;
                    break;
#else
                    source(path,depth+1);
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
    ctx=(u16*)(PCC_WORK+0x400u)+depth*8;
    name=(char*)ctx[0];offset=ctx[1];
    level=ctx[2];disabled=ctx[3];seenElse=ctx[4];matched=ctx[5];
    }
#else
    if(level)die("missing endif");
#ifdef PCC_DRIVER
    if(comment)die("open comment");
#endif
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
#if !defined(__PCC65__) && !defined(PCC_BRK32)
    fastinit();
#endif
    LOCALCOUNT=EXT=0;
    STORE->ino=0;STORE->count=0;
    *(u8*)(PCC_STATE+0x4bcu)=0;
    *(u16*)(PCC_STATE+0x4c0u)=0; /* discard any interrupted initializer continuation */
    STORE->ram=*os->banks>15?240:(*os->banks-1)*16;
    if(setjmp(abortCC)){freePages();return 1;}
#else
    if(setjmp(abortCC))return 1;
#endif
    if(strstr(argv[0],"cpp"))mode='E';
    for(i=1;i<argc;i++){
        char *a=argv[i];
        if(EQ(a,"-o")&&i+1<argc)dest=argv[++i];
        else if(!strncmp(a,"-D",2))define(a+2);
        else if(USE_PCC&&EQ(a,"-32"))mode='3';
        else if(EQ(a,"-O"))continue;
        else if(a[0]=='-'&&a[1]&&!a[2]&&strchr("bScE",a[1]))mode=a[1];
        else if(!file)file=a;
        else if((mode=='n'||mode=='3')&&strlen(driverArgs)+strlen(a)<90){strcat(driverArgs," ");strcat(driverArgs,a);}
        else die("one C file");
    }
#ifdef PCC_BRK32
    if(mode!='S'&&mode!='E')die("use sh /lib/cc32");
#endif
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
    strcpy(input65,"__PCC_ANSI__ 1");define(input65);
    text65=(char*)(PCC_SOURCE+0x1ffu);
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
#ifdef PCC_BRK32
    {u8 extensions=findMacro("__PCC_CORE",10)==count?EXT:0;
    memset((char*)PCC_STATE,0,1026);
    EXT=extensions;} /* Macro pointers are no longer live. */
#endif
    memcpy((char*)PCC_STATE,USE_PCC?"PCC!":"CPP!",4);
    driverArgs[0]=mode;driverArgs[1]=' ';strcpy(driverArgs+2,dest?dest:"a.out");
#ifdef PCC_DRIVER
    if(EXT&&findMacro("__PCC_CORE",10)==count){chain(EXT&1?"/lib/pcatypes":EXT&2?"/lib/pcarec":"/lib/pcaframe",driverArgs);return 0;}
#endif
#ifdef PCC_BRK32
    if(STORE->count>=8){chain("/lib/pca16",driverArgs);return 0;}
#endif
    chain(USE_PCC?(STORE->ram>=16?"/lib/pcasig":"/lib/pca1"):"/bin/cc1",driverArgs);return 0;
}
