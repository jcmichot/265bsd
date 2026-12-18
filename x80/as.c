/* Assembleur résident. Deux lectures du source, sans charger le fichier entier. */
#include "lib.h"
#include "obj.h"
#include <ctype.h>
#include <setjmp.h>
typedef struct {char name[5];u8 mode,code;} Op;
#include "ops.h"
/* Transférer le texte par blocs pendant la deuxième passe. */
static u8 bytes[512];
static u8 section;
static u16 dataStart,bssStart;
static void fail(const char *s);
static void appendOut(void *data,u16 n);
static u16 ino,out;
static u32 offset;
static char *created;
static char inputLine[160],word[48],*p;
static u16 pc,origin,flags;
static u32 lineno;
static u8 temporary,pass,object,part;
static u16 nr,index65;
static u16 addend;
static jmp_buf abortAs;
static void fail(const char *s){
    outs("as: line ");dec80(lineno,1);putchar(' ');puts80(s);longjmp(abortAs,1);
}
static void selectSection(u8 next){
    if(!object)return;
    if(next<section)fail("expected .text .data .bss order");
    if(next&&section==0)dataStart=pc;
    if(next==2&&section!=2)bssStart=pc;
    section=next;
}
static char peek(void){
    while(*p==' '||*p=='\t'||*p=='\r')p++;
    if(*p==';')*p=0;
    return *p;
}
static u8 eat(char c){if(peek()!=c)return 0;p++;return 1;}
static void need(char c){if(!eat(c))fail("delimiter");}
static void token(void){
    u8 n=0;
    peek();
    while(isalnum(*p)||*p=='_'||*p=='.'){
        if(n==46)fail("token too long");
        word[n++]=*p++;
    }
    word[n]=0;if(!n)fail("name expected");
}
#define PAGE_ERROR fail
#include "sympage.h"
static Store65 relocStore;
/* A relocation still occupies six bytes. The two low bits of kind
 * describe the operation, the other bits extend the symbol index. */
#define RECORDS ((Rel65*)0x0c00)
static u16 symbol(void){
    u16 id;
    if(strlen(word)>12)fail("name >12");
    id=search65(word,!pass);
    if(id==count65)fail("unknown symbol");
    return id;
}
static void define(u16 i,u16 v,u8 absolute){
    Name65 *s=entry65(i,!pass);
    if(pass){if(s->value!=v)fail("phase error");return;}
    if(s->type!='?'&&s->type!='U')fail("duplicate");
    s->type=absolute?'A':s->type=='U'?'T':'t';
    s->value=v;
}
static u16 literal(void){
    u16 v=0;
    u8 base=10,n=0,d;
    if(eat('$'))base=16;
    else if(eat('%'))base=2;
    else if(p[0]=='0'&&p[1]=='x'){p+=2;base=16;}
    else if(eat(39)){v=(u8)*p;if(!v)fail("character");p++;need(39);return v;}
    while(isxdigit(*p)){
        d=isdigit(*p)?*p-'0':tolower(*p)-'a'+10;
        if(d>=base||v>(65535u-d)/base)fail("number");
        v=v*base+d;n++;p++;
    }
    if(!n)fail("number expected");
    return v;
}
static u16 expr(void){
    u16 v=0;
    index65=65535u;part=eat('<')?1:eat('>')?2:0;addend=0;
    if(isalpha(peek())||*p=='_'||*p=='.'){
        token();index65=symbol();
        v=entry65(index65,0)->value;
        if(pass&&entry65(index65,0)->type=='?' )fail("undefined");
        if(pass&&!object&&entry65(index65,0)->type=='U')fail("external");
        if(entry65(index65,0)->type!='A')v+=origin;
    }else if(eat('-'))v=-literal();else v=literal();
    if(eat('+'))addend=literal();else if(eat('-'))addend=-literal();
    v+=addend;
    return part==1?(u8)v:part==2?v>>8:v;
}
static void byte(u8 b){
    if(pc>=(object?65535u:7680u))fail("image size");
    if(section==2)fail("initialized bss");
    if(pass){
        bytes[pc&511]=b;
        if((pc&511)==511)appendOut(bytes,512);
    }
    pc++;
}
static void operand(u16 v,u8 wide){
    Rel65 *r;
    if(pass&&object&&index65!=65535u&&entry65(index65,0)->type!='A'){
        if(nr==MAXREL||(!wide&&!part)||(wide&&part))fail("relocation");
        r=RECORDS+nr%85;
        r->pos=pc;r->index=index65;r->kind=part|((index65>>8)<<2);
        r->add=addend;
        if(++nr%85==0)page65(&relocStore,2,nr/85-1,RECORDS);
    }
    if(pass&&!wide&&v>255&&v<0xff80)fail("byte range");
    byte(v);if(wide)byte(v>>8);
}
static void branch(u16 v){
    int d=v-(origin+pc+1);
    if(pass&&(d< -128||d>127||part||(index65!=65535u&&entry65(index65,0)->type=='U')))fail("branch range");
    byte(d);
}
static const Op *lookup(char *s,u8 mode){
    u8 key,id;
    if(strlen(s)<3)return 0;
    key=s[0]+(s[1]<<2)+(s[2]<<4)+mode;
    for(id=opcodeHead[key];id;id=opcodeNext[id-1]){
        const Op *q=ops+id-1;
        if(q->mode==mode&&SAME(q->name,s))return q;
    }
    return 0;
}
static void instruction(void){
    char mn[5];
    u8 m,small;
    u16 v=0;
    const Op *q;
    if(strlen(word)>4)fail("opcode");
    strcpy(mn,word);
    for(m=0;mn[m];m++)mn[m]=tolower(mn[m]);
    if((q=lookup(mn,IMP))!=0){byte(q->code);return;}
    if((q=lookup(mn,REL))!=0){byte(q->code);branch(expr());return;}
    if((q=lookup(mn,BIT))!=0){byte(q->code);operand(expr(),0);need(',');branch(expr());return;}
    if(eat('#')){m=IMM;v=expr();}
    else if(eat('(')){
        v=expr();
        if(eat(',')){need(tolower(peek())=='x'?*p:'x');need(')');m=SAME(mn,"jmp")?AI:IX;}
        else{need(')');if(eat(',')){if(tolower(peek())!='y')fail("Y");p++;m=IY;}
             else m=SAME(mn,"jmp")?IND:ZI;}
    }else if(lookup(mn,ACC)&&(!peek()||(tolower(*p)=='a'&&!isalnum(p[1])&&p[1]!='_'))){
        if(*p)p++;m=ACC;
    }else{
        v=expr();m=ABS;
        if(eat(',')){
            if(tolower(peek())=='x')m=AX;else if(tolower(*p)=='y')m=AY;else fail("index");
            p++;
        }
        small=m-ABS+ZP;
        if(v<256&&(index65==65535u||part||entry65(index65,0)->type=='A')&&lookup(mn,small))m=small;
    }
    q=lookup(mn,m);if(!q)fail("opcode or addressing");
    byte(q->code);
    if(m!=ACC)operand(v,(m>=ABS&&m<=AY)||m==IND||m==AI);
}
static void parse(void){
    u16 i;
    u8 w;
    u16 n;
    p=inputLine;
    while(peek()){
        token();
        if(eat(':')){define(symbol(),pc,0);continue;}
        if(eat('=')){i=symbol();define(i,expr(),1);continue;}
        if(*word!='.'){instruction();continue;}
        if(SAME(word,".text")){selectSection(0);continue;}
        if(SAME(word,".data")){selectSection(1);continue;}
        if(SAME(word,".bss")){selectSection(2);continue;}
        if(SAME(word,".comm")){
            if(!object)fail("use -o");
            selectSection(2);token();i=symbol();need(',');n=literal();
            if(!pass&&entry65(i,1)->type=='?')entry65(i,1)->type='U';
            define(i,pc,0);
            if(n>(object?65535u:7680u)-pc)fail("bss size");
            pc+=n;continue;
        }
        if(SAME(word,".c65")){flags|=CRT65;continue;}
        if(SAME(word,".globl")||SAME(word,".global")||SAME(word,".extern")){
            do{token();i=symbol();if(entry65(i,1)->type=='?')entry65(i,1)->type='U';
                else if(entry65(i,1)->type=='t')entry65(i,1)->type='T';}while(eat(','));
        }else if(SAME(word,".equ")){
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
    }
}
static void source(u16 ino,u8 depth){
    char buffer[128],*q;
    u8 i,n,used=0;
    u32 at=0;
    u16 child;
    if(!ino||depth>3)fail("source");
    do{
        n=vol->read(ino,at,buffer,128);
        for(i=0;i<n;i++){
            if(!buffer[i])fail("binary input");
            if(buffer[i]!='\n'){if(used>=158)fail("inputLine length");inputLine[used++]=buffer[i];continue;}
            inputLine[used]=0;used=0;lineno++;p=inputLine;
            if(peek()=='.'&&!strncmp(p,".include",8)){
                p+=8;need('"');q=strchr(p,'"');if(!q)fail("include");*q=0;
                child=vol->find(p);source(child,depth+1);
            }else parse();
        }
        at+=n;
    }while(n==128);
    if(at!=vol->size(ino))fail("read");
    if(used){inputLine[used]=0;lineno++;parse();}
}
static void appendOut(void *data,u16 n){
    if(n&&vol->write(out,offset,data,n)!=n)fail("disk full");
    offset+=n;
}
int program(int argc,char **argv){
    char *file=0,*dest="a.out",*linkName=0,cmd[110];
    u16 i;
    u8 cleanup=0;
    Exec h;
    u16 first;
    open65(&table65,"/tmp/.as.sym",1,9);
    open65(&relocStore,"/tmp/.as.rel",9,16);
    if(setjmp(abortAs)){
        close65(&table65);close65(&relocStore);
        if(created)vol->unlink(created,0);
        if(temporary)vol->unlink(temporary==1?"/tmp/.c136.s":"/tmp/.pcc.s",0);
        return 1;
    }
    for(i=1;i<argc;i++){
        if(SAME(argv[i],"-o")&&i+1<argc){dest=argv[++i];object=1;}
        else if(SAME(argv[i],"-P")&&i+1<argc){
            linkName=argv[++i];dest="/tmp/.pcc.o";object=1;
        }else if(SAME(argv[i],"-T"))cleanup=1;
        else if(!file)file=argv[i];
        else if(!object)dest=argv[i];else fail("arguments");
    }
    if(!file)fail("missing source");
    if(cleanup&&object&&SAME(file,"/tmp/.c136.s"))temporary=1;
    if(cleanup&&object&&SAME(file,"/tmp/.pcc.s"))temporary=2;
    if(vol->find(dest)||(linkName&&(strlen(linkName)>47||vol->find(linkName))))fail("output exists");
    ino=vol->find(file);origin=object?0:0x8000;

    source(ino,0);first=pc;
    for(i=0;i<count65;i++)if(entry65(i,0)->type=='?')fail("undefined symbol");
    memset(&h,0,sizeof(h));
    out=os->save(dest,&h,16,0);if(!out)fail("create");
    created=dest;offset=16;pass=1;section=0;lineno=pc=0;source(ino,0);
    if(pc!=first||!pc)fail("size");
    h.magic=OMAGIC;
    if(object){h.flags=OBJ65|flags;h.reloc=nr*6;h.syms=count65*16+6;}
    else{if(flags)fail("use -o and ld");byte(0x4c);byte(6);byte(3);h.entry=origin;}
    if(!section)dataStart=pc;
    if(section!=2)bssStart=pc;
    h.codeSize=dataStart;h.data=bssStart-dataStart;h.bss=pc-bssStart;
    appendOut(bytes,bssStart&511);
    if(object){
        /* Preserve the final partial relocation page before reusing its buffer. */
        if(nr>85&&nr%85)page65(&relocStore,2,nr/85,RECORDS);
        for(i=0;i<nr;i+=85){
            if(nr>=85)page65(&relocStore,1,i/85,RECORDS);
            appendOut(RECORDS,(nr-i>85?85:nr-i)*6);
        }
        for(i=0;i<count65;i+=28)
            appendOut(entry65(i,0),(count65-i>28?28:count65-i)*16);
        appendOut("N65!",4);first=count65;appendOut(&first,2);
    }
    close65(&table65);close65(&relocStore);
    if(vol->write(out,0,&h,16)!=16)fail("header");
    if(!object&&!os->chmodx(out))fail("chmod");
    if(temporary)vol->unlink(temporary==1?"/tmp/.c136.s":"/tmp/.pcc.s",0);
    if(linkName){
        strcpy(cmd,"-P -o ");strcat(cmd,linkName);
        strcat(cmd," /lib/crt0.o /tmp/.pcc.o -lc");
        strcpy(os->arguments,cmd);os->command="/bin/ld";os->monitor->m->refresh=7;
    }
    outs(object?"OBJECT BYTES ":"NATIVE BYTES ");dec80(pc,1);putchar(10);return 0;
}
