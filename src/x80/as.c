/* Native two-pass 65C02 assembler. Read one source block at a time. */
#include "lib.h"
#include "obj.h"
/* The guest lexer and opcodes use ASCII, independently of locale. */
#define LOWER(c) ((c)|32)
#define ALPHA(c) ((u8)(LOWER(c)-'a')<26)
#define ALNUM(c) (ALPHA(c)||(u8)((c)-'0')<10)
#include <setjmp.h>
/* Shared with aslex.s. The scanner never retains a zero-page pointer
 * over a C call. Keep these out of the software stack on the hot path. */
extern char word[48];
char *p;
u8 wordLen, opCode;
char peek(void);
u8 eat(char c);
void token(void);
void tokenReady(void);
u8 opcodes(void);
u16 asNumber(void);
void fail(const char *s);
#include "ops.h"
/* Text staging is only live in pass two. See _byte in aslex.s. */
#define textBlock ((u8*)0x7100) /* linker name window, idle in as */
u8 section;
static u16 dataStart,bssStart;

void flushBlock(void);
void byte(u8 b);
static u16 ino,out;
static u32 offset;
static char *created,*scratchSource;
char *cursor,*limit;
char *nextLine(void);
u16 pc,fill;
static u16 origin,flags;
static u32 lineno;
u8 pass,object;
static u8 temporary,part;
/* Count unique definitions and imports. Compare with count65 before
 * pass two instead of faulting every symbol page back into memory. */
static u16 known65;
static u16 nr,index65;
static u8 relSlot,relPage;
static u16 addend;
static jmp_buf abortAs;
void fail(const char *s){
    outs("as: line ");dec80(lineno,1);putchar(' ');puts80(s);longjmp(abortAs,1);
}
static void selectSection(u8 next){
    if(!object)return;
    if(next<section)fail("expected .text .data .bss order");
    if(next&&section==0)dataStart=pc;
    if(next==2&&section!=2)bssStart=pc;
    section=next;
}
static void need(char c){if(!eat(c))fail("delimiter");}
#define PAGE_ERROR fail
#define ASSEMBLER_CACHE
#include "sympage.h"
static Store65 relocStore;
/* A relocation occupies six bytes. The two low bits of kind
 * describe the operation, the other bits extend the symbol index. */
#define RECORDS ((Rel65*)0x0c00)
static u16 symbol(void){
    u16 id;
    if(wordLen>12)fail("name >12");
    id=search65(word,!pass);
    if(id==count65)fail("unknown symbol");
    return id;
}
static void define(u16 i,u16 v,u8 absolute){
    Name65 *s=entry65(i,!pass);
    if(pass){if(s->value!=v)fail("phase error");return;}
    if(s->type!='?'&&s->type!='U')fail("duplicate");
    if(s->type=='?')++known65;
    s->type=absolute?'A':s->type=='U'?'T':'t';
    s->value=v;
}
static u16 literal(void){
    u8 c;
    if(peek()!=39)return asNumber();
    c=*++p;
    if(!c)fail("character");
    p++;
    need(39);
    return c;
}
/* Cache the type, never a pointer into a pageable bucket. */
static char symType;
static u16 expr(void){
    static u16 v;
    static Name65 *sym;
    char c=peek();
    index65=65535u;
    symType='A';
    part=0;addend=0;
    if(c=='<'||c=='>'){
        part=c=='<'?1:2;
        ++p;c=peek();
    }
    if(ALPHA(c)||c=='_'||c=='.'){
        token();index65=symbol();
        sym=resolved65;
        v=sym->value;
        symType=sym->type;
        if(pass&&symType=='?')fail("undefined");
        if(pass&&!object&&symType=='U')fail("external");
        if(symType!='A')v+=origin;
    }else if(c=='-'){++p;v=-literal();}
    else v=c==39?literal():asNumber();
    c=peek();
    if(c=='+'||c=='-'){
        ++p;
        addend=literal();
        if(c=='-')addend=-addend;
        v+=addend;
    }
    return part==1?(u8)v:part==2?v>>8:v;
}
static void operand(u16 v,u8 wide){
    Rel65 *r;
    if(pass&&object&&symType!='A'){
        if(nr==MAXREL||(!wide&&!part)||(wide&&part))fail("relocation");
        /* Defer the spill: a full final page still fits in MAIN. */
        if(relSlot==85){
            page65(&relocStore,2,relPage++,RECORDS);
            relSlot=0;
        }
        r=RECORDS+relSlot;
        r->pos=pc;r->index=index65;r->kind=part|((index65>>8)<<2);
        r->add=addend;
        ++nr;
        ++relSlot;
    }
    if(pass&&!wide&&v>255&&v<0xff80)fail("byte range");
    byte(v);if(wide)byte(v>>8);
}
static void branch(u16 v){
    int d=v-(origin+pc+1);
    if(pass&&(d< -128||d>127||part||(symType=='U')))fail("branch range");
    byte(d);
}
static void instruction(void){
    static u8 m,small;
    static u16 v;
    static const u8 *codes;
    u8 mode=opcodes();
    if(mode!=255){
        byte(opCode);
        if(mode==IMP)return;
        if(mode==REL){branch(expr());return;}
        v=expr();
        if(mode==ZP&&(v>=256||(!part&&symType!='A')))
            fail("zero page");
        operand(v,0);
        if(mode==BIT){need(',');branch(expr());}
        return;
    }
    codes=modeCodes+2*(u16)opCode;
    if(eat('#')){m=IMM;v=expr();}
    else if(eat('(')){
        v=expr();
        if(eat(',')){need(LOWER(peek())=='x'?*p:'x');need(')');m=codes[IND]!=MISSING?AI:IX;}
        else{need(')');if(eat(',')){if(LOWER(peek())!='y')fail("Y");p++;m=IY;}
             else m=codes[IND]!=MISSING?IND:ZI;}
    }else if(codes[ACC]!=MISSING&&(!peek()||(LOWER(*p)=='a'&&!ALNUM(p[1])&&p[1]!='_'))){
        if(*p)p++;m=ACC;
    }else{
        v=expr();m=ABS;
        if(eat(',')){
            if(LOWER(peek())=='x')m=AX;else if(LOWER(*p)=='y')m=AY;else fail("index");
            p++;
        }
        small=m-ABS+ZP;
        if(v<256&&(part||symType=='A')&&codes[small]!=MISSING)m=small;
    }
    if(codes[m]==MISSING)fail("opcode or addressing");
    byte(codes[m]);
    if(m!=ACC)operand(v,(m>=ABS&&m<=AY)||m==IND||m==AI);
}
static void declareName(void){
    Name65 *s;
    if(pass)return; /* Already promoted on the first scan. */
    s=resolved65;
    if(s->type=='?'||s->type=='t'){
        if(s->type=='?'){++known65;s->type='U';}
        else s->type='T';
        if(current65==BUCKET)dirty65=1;
    }
}
static void parse(void){
    static u16 i,n;
    static u8 w;
    /* source already positioned p after leading spaces and comments. */
    if(!*p)return;
    do{
        tokenReady();
        if(peek()==':'){++p;define(symbol(),pc,0);continue;}
        if(*p=='='){++p;i=symbol();define(i,expr(),1);continue;}
        if(*word!='.'){instruction();continue;}
        if(SAME(word,".extern")||SAME(word,".globl")||SAME(word,".global")){
            do{token();symbol();declareName();}while(eat(','));
            continue;
        }
        if(SAME(word,".text")){selectSection(0);continue;}
        if(SAME(word,".data")){selectSection(1);continue;}
        if(SAME(word,".bss")){selectSection(2);continue;}
        if(SAME(word,".comm")){
            if(!object)fail("use -o");
            selectSection(2);token();i=symbol();need(',');n=literal();
            if(!pass&&resolved65->type=='?')declareName();
            define(i,pc,0);
            if(n>(object?65535u:7680u)-pc)fail("bss size");
            pc+=n;continue;
        }
        if(SAME(word,".c65")){flags|=CRT65;continue;}
        if(SAME(word,".equ")){
            token();i=symbol();need(',');define(i,expr(),1);
        }else if(SAME(word,".word")||SAME(word,".byte")){
            w=SAME(word,".word");do{n=expr();operand(n,w);}while(eat(','));
        }else if(SAME(word,".ascii")||SAME(word,".asciz")){
            w=SAME(word,".asciz");need('"');
            while(*p&&*p!='"'){
                if(*p=='\\'){p++;if(!*p)fail("escape");byte(*p=='n'?10:*p);}
                else byte(*p);
                p++;
            }
            need('"');if(w)byte(0);
        }else if(SAME(word,".space")){n=literal();
            if(section==2){if(n>(object?65535u:7680u)-pc)fail("bss size");pc+=n;}
            else while(n--)byte(0);}
        else if(SAME(word,".align")){n=literal();if(!n)fail("alignment");while(pc%n)byte(0);}
        else if(SAME(word,".org")){n=literal();if(n<origin+pc)fail("org");while(pc<n-origin)byte(0);}
        else fail("directive");
    }while(*p&&peek());
}
/* Keep only resume positions for suspended inputs. The single read
 * window is refilled after an include. Nesting never consumes the CPU
 * stack. The current line borrows the rest of the free MAIN arena. */
typedef struct SourceFrame {
    struct SourceFrame *prev;
    u16 file;
    u32 resume;
} SourceFrame;

static void source(u16 file){
    static SourceFrame *top,*f;
    static u32 at;
    static u16 used,child,n,len;
    static char *q,*end,*inputLine;
    /* $0a00 and $0c00 belong to symbols and relocations. The third
     * scratch page holds a complete V7 block during both passes. */
    static char *const buffer=(char*)0x0e00;
    at=0;used=0;top=0;
    if(!file&&temporary!=3)fail("source");
    for(;;){
        if(fastmark()>=0xbfff)fail("source memory");
        /* Only the short K&R generator may supply an in-memory stream.
         * Copy it before each pass because the tokenizer edits the line. */
        if(temporary==3){
            n=at?0:*(u8*)0x7500;
            memcpy(buffer,(char*)0xf00,n);
        }else n=vol->read(file,at,buffer,512);
        if(n&&memchr(buffer,0,n))fail("binary input");
        cursor=buffer;limit=buffer+n;
        while(cursor<limit || (!n&&used)){
            /* Scan each block in place. Only lines crossing a block
             * boundary or lacking a final LF need the scratch arena. */
            inputLine=cursor;
            end=nextLine();
            if(!end||used){
                len=(end?end:limit)-inputLine;
                if(len>0xbfff-fastmark()-used)fail("line memory");
                memcpy((char*)fastmark()+used,inputLine,len);
                used+=len;
                if(!end&&n)break;
                inputLine=(char*)fastmark();
                inputLine[used]=0;
                used=0;
            }
            lineno++;p=inputLine;
            if(peek()=='.'&&p[1]=='i'&&!strncmp(p,".include",8)){
                if(temporary==3)fail("unexpected include");
                p+=8;need('"');q=strchr(p,'"');if(!q)fail("include");*q=0;
                child=vol->find(p);
                if(!child)fail("source");
                if(child==file)fail("include cycle");
                for(f=top;f;f=f->prev)if(child==f->file)fail("include cycle");
                f=fastalloc(sizeof(SourceFrame));
                if(!f)fail("include memory");
                f->prev=top;f->file=file;f->resume=at+(u16)(cursor-buffer);
                top=f;file=child;at=0;
                goto nextInput;
            }
            parse();
        }
        at+=n;
        if(n==512 || used)continue;
        if(temporary==3)return;
        if(at!=vol->size(file))fail("read");
        if(!top)return;
        file=top->file;at=top->resume;
        f=top;top=f->prev;fastrelease((u16)f);
nextInput:;
    }
}
/* Keep the V7 offset sector-aligned, including the a.out header.
 * Relocations, symbols and the trailer share the last text sector. */
void flushBlock(void){
    if(vol->write(out,offset,textBlock,fill)!=fill)fail("disk full");
    offset+=fill;
    fill=0;
}
static void appendOut(void *data,u16 n){
    u16 room=512-fill;
    if(n>=room){
        memcpy(textBlock+fill,data,room);
        fill=512;
        flushBlock();
        data=(u8*)data+room;
        n-=room;
    }
    memcpy(textBlock+fill,data,n);
    fill+=n;
}
int program(int argc,char **argv){
    char *file=0,*dest="a.out",*linkName=0;
    /* The chain command is built after the final output flush. */
    char *cmd=(char*)textBlock;
    u16 i;
    u8 cleanup=0,aux32=0;
    Exec h;
    u16 first;
    fastinit();farinit(1);
    /* Reserve one more name page only if the previous release's full
     * scratch allowance for nested .include and long lines survives. */
#ifndef AS_NO_PIN
    if(fastmark()<=0xb6d5)extra65=fastalloc(512);
#endif
    faropen(&table65,"/tmp/.as.sym",(u8*)0x7300,147);
    faropen(&relocStore,"/tmp/.as.rel",(u8*)0x7400,129);
    if(setjmp(abortAs)){
        close65(&table65);close65(&relocStore);
        if(created)vol->unlink(created,0);
        if(scratchSource)vol->unlink(scratchSource,0);
        return 1;
    }
    for(i=1;i<argc;i++){
        if(SAME(argv[i],"-o")&&i+1<argc){dest=argv[++i];object=1;}
        else if((SAME(argv[i],"-P")||SAME(argv[i],"-3"))&&i+1<argc){
            aux32=argv[i][1]=='3';
            linkName=argv[++i];dest="/tmp/.pcc.o";object=1;
        }else if(SAME(argv[i],"-T"))cleanup=1;
        else if(!file)file=argv[i];
        else if(!object)dest=argv[i];else fail("arguments");
    }
    if(!file)fail("missing source");
    if(cleanup&&object&&(SAME(file,"/tmp/.c136.s")||SAME(file,"/tmp/.pcc.s")||
                         SAME(file,"/tmp/.c2.s")))scratchSource=file;
    if(vol->find(dest)||(linkName&&(strlen(linkName)>47||vol->find(linkName))))fail("output exists");
    if(cleanup&&object&&file[0]==28&&!file[1])temporary=3;
    else ino=vol->find(file);
    origin=object?0:0x8000;

    source(ino);first=pc;
    if(known65!=count65)fail("undefined symbol");
    memset(&h,0,sizeof(h));
    out=vol->create(dest,0);if(!out)fail("create");
    memset(textBlock,0,16);
    created=dest;fill=16;pass=1;section=0;lineno=pc=0;source(ino);
    if(pc!=first||!pc)fail("size");
    h.magic=OMAGIC;
    if(object){h.flags=OBJ65|flags;h.reloc=nr*6;h.syms=count65*16+6;}
    else{if(flags)fail("use -o and ld");byte(0x4c);byte(6);byte(3);h.entry=origin;}
    if(!section)dataStart=pc;
    if(section!=2)bssStart=pc;
    h.codeSize=dataStart;h.data=bssStart-dataStart;h.bss=pc-bssStart;

    if(object){
        /* After assembly the V7 input window is free. Read older
         * relocation pages there and keep the last page in MAIN. */
        for(i=0;i<relPage;i++){
            page65(&relocStore,1,i,(void*)0x0e00);
            appendOut((void*)0x0e00,510);
        }
        appendOut(RECORDS,relSlot*6);
        for(i=0;i<count65;i+=28)
            appendOut(entry65(i,0),(count65-i>28?28:count65-i)*16);
        appendOut("N65!",4);first=count65;appendOut(&first,2);
    }
    close65(&table65);close65(&relocStore);
    if(!offset)memcpy(textBlock,&h,16);
    else if(vol->write(out,0,&h,16)!=16)fail("header");
    if(fill)flushBlock();
    if(!object&&!os->chmodx(out))fail("chmod");
    if(scratchSource)vol->unlink(scratchSource,0);
    if(linkName && *linkName==29){
        /* An explicit link plan survived the compiler passes. Only
         * this path needs the extra selector. Never store it on disk. */
        strcpy(cmd,"-P ");strcat(cmd,linkName);
        strcpy(os->arguments,cmd);os->command="/lib/ccmode";
        os->monitor->m->refresh=7;
    }else if(linkName){
        strcpy(cmd,"-P -o ");strcat(cmd,linkName);
        strcat(cmd," /lib/crt0.o /tmp/.pcc.o -lc");
        strcpy(os->arguments,cmd);os->command=aux32?"/bin/ld32":"/bin/ld";os->monitor->m->refresh=7;
    }
    outs(object?"OBJECT BYTES ":"NATIVE BYTES ");dec80(pc,1);putchar(10);return 0;
}
