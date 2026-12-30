/* Integer pattern/action interpreter for the 16 KiB foreground overlay.
 * Parse each rule against the current record. Temporary strings last
 * through a statement, variables and associative keys last through END. */
#include "lib.h"
#include <setjmp.h>
static jmp_buf abortAwk;
static char script[1025],recordText[384],copy[384],*field[33],*p;
static char names[24][32],values[24][48],pool[384],separator=' ',ofs=' ';
static u8 nv,nf,skip,stop,depth;
static u16 nr,used;
static u8 data[512];
static void bad(char *s){outs("awk: ");puts80(s);longjmp(abortAwk,1);}
static char *space(char *s){while(*s==' '||*s==9||*s==13)s++;return s;}
static void ws(void){p=space(p);}
static char *allocstr(u16 n){
    char *s=pool+used;
    if(n>=sizeof(pool)-used)bad("expression too long");
    used+=n+1;return s;
}
static char *numberstr(int n){char *s=allocstr(7);itoa(n,s,10);return s;}
static u8 digit(char c){return c>='0'&&c<='9';}
static u8 idchar(char c){
    return digit(c)||(c>='a'&&c<='z')||(c>='A'&&c<='Z')||c=='_';
}
static u8 word(char *s){
    u8 n=strlen(s);
    if(strncmp(s,p,n)||idchar(p[n]))return 0;
    p+=n;ws();return 1;
}
static char *expression(void);
static char *variable(void){
    char *a=p,*key,*index;
    u8 i;
    while(idchar(*p))p++;
    if(a==p||p-a>30)bad("variable expected");
    key=allocstr(31);memcpy(key,a,p-a);key[p-a]=0;
    if(*p=='['){
        p++;index=expression();
        if(*p!=']'||strlen(key)+strlen(index)>30)bad("bad subscript");
        p++;strcat(key,"[");strcat(key,index);
    }
    for(i=0;i<nv;i++)if(!strcmp(names[i],key))return values[i];
    if(nv==24)bad("variable limit");
    strcpy(names[nv],key);return values[nv++];
}
static char escape(char c){return c=='n'?10:c=='t'?9:c;}
static char *quoted(char end){
    char *a=allocstr(0),c;
    p++;
    while(*p&&*p!=end){
        c=*p++;
        if(c==92&&*p){
            if(end=='/'&&*p!='/'&&*p!='n'&&*p!='t'){
                if(used>=sizeof(pool))bad("literal limit");
                pool[used++-1]=92;
            }
            c=escape(*p++);
        }
        if(used>=sizeof(pool))bad("literal limit");
        pool[used++-1]=c;
    }
    if(!*p)bad("unclosed literal");
    p++;pool[used-1]=0;return a;
}
static char *primary(void){
    char *a,*b;
    unsigned n;
    ws();
    if(*p=='"')return quoted('"');
    if(*p=='$'){
        p++;if(word("NF"))n=nf;
        else{if(!digit(*p))bad("field expected");n=atoi(p);while(digit(*p))p++;}
        return n>nf?"":field[n];
    }
    if(*p=='('){
        p++;a=expression();if(*p!=')')bad("missing )");p++;return a;
    }
    if(*p=='-'){
        p++;if(++depth>6)bad("expression depth");
        a=numberstr(-atoi(primary()));depth--;return a;
    }
    if(digit(*p)){n=atoi(p);while(digit(*p))p++;return numberstr(n);}
    if(word("NF"))return numberstr(nf);
    if(word("NR"))return numberstr(nr);
    if(word("length")){
        a=*p=='('?primary():recordText;return numberstr(strlen(a));
    }
    a=variable();
    if(*p=='+'&&p[1]=='+'){
        b=numberstr(atoi(a));itoa(atoi(a)+1,a,10);p+=2;return b;
    }
    return a;
}
static char *product(void){
    char *a=primary(),op;
    int x,y;
    ws();
    while(*p=='*'||*p=='/'||*p=='%'){
        op=*p++;x=atoi(a);y=atoi(primary());
        if(!y&&op!='*')bad("division by zero");
        a=numberstr(op=='*'?x*y:op=='/'?x/y:x%y);ws();
    }
    return a;
}
static char *expression(void){
    char *a,op;
    int x,y;
    if(++depth>6)bad("expression depth");
    a=product();
    while(*p=='+'||*p=='-'){
        op=*p++;x=atoi(a);y=atoi(product());
        a=numberstr(op=='+'?x+y:x-y);
    }
    depth--;return a;
}
#include "re/request.h"
static u8 search(char *s){
    u8 result;
    ws();if(*p!='/')bad("expected /pattern/");
    request->patternText=quoted('/');
    request->subject=s;
    result=rx();
    if(result==2)bad("RE error");
    return result;
}

static u8 numeric(char *a){
    if(*a=='-')a++;
    if(!*a)return 0;
    while(digit(*a))a++;
    return !*a;
}
static u8 condition(void){
    char *a,*b,c;
    int x,y,d;
    u8 eq;
    if(*p=='/')return search(recordText);
    a=expression();c=*p;
    if(c=='~'){p++;return search(a);}
    if(c=='!'&&p[1]=='~'){p+=2;return !search(a);}
    if(!c||!strchr("<>=!",c))return numeric(a)?atoi(a)!=0:*a!=0;
    p++;eq=*p=='=';if(eq)p++;
    b=expression();
    if(numeric(a)&&numeric(b)){x=atoi(a);y=atoi(b);d=x<y?-1:x>y;}
    else d=strcmp(a,b);
    if(c=='!')return d!=0;
    if(c=='=')return d==0;
    if(!d)return eq;
    return c=='<'?d<0:d>0;
}
/* Iterate in insertion order. Snapshot the high-water mark to exclude
 * keys created by the loop body. The body is a single statement. */
static void statement(void);
static u8 looping;
static void eachKey(void){
    char *key,*prefix,*body,*q;
    u8 i,n,limit=nv;
    if(looping||*p!='(')bad("expected for (k in a)");
    p++;ws();key=variable();ws();
    if(!word("in"))bad("expected in");
    prefix=p;while(idchar(*p))p++;
    n=p-prefix;ws();
    if(!n||*p!=')')bad("array expected");
    body=space(p+1);looping=1;q=body;
    for(i=0;i<limit;i++){
        if(strncmp(names[i],prefix,n)||names[i][n]!='[')continue;
        strcpy(key,names[i]+n+1);used=0;p=body;statement();q=p;
        if(skip||stop)break;
    }
    if(q==body)while(*q&&*q!=';'&&*q!=10)q++;
    looping=0;p=q;
}
static void statement(void){
    char *a,*b,op;
    int n;
    if(word("for")){eachKey();return;}
    if(word("next")){skip=1;return;}
    if(word("exit")){stop=1;return;}
    if(word("print")){
        if(!*p||*p==';'||*p==10)outs(recordText);
        else for(;;){
            outs(expression());
            if(*p!=',')break;
            p++;putchar(ofs);
        }
        putchar(10);return;
    }
    if(word("printf")){
        a=expression();
        while(*a){
            if(*a!='%'){putchar(*a++);continue;}
            if(*++a=='%'){putchar(*a++);continue;}
            if(*p!=','||(*a!='s'&&*a!='d'))bad("printf format");
            p++;b=expression();outs(*a++=='d'?numberstr(atoi(b)):b);
        }
        return;
    }
    if((!strncmp(p,"OFS",3)&&!idchar(p[3]))||(!strncmp(p,"FS",2)&&!idchar(p[2]))){
        u8 out=*p=='O';p+=out?3:2;ws();
        if(*p!='=')bad("expected =");
        p++;a=expression();if(out)ofs=*a;else separator=*a;return;
    }
    a=variable();ws();op=*p;
    if(!op)bad("assignment expected");
    p++;
    if(op=='+'&&*p=='+'){p++;itoa(atoi(a)+1,a,10);return;}
    if(op!='='){
        if((op!='+'&&op!='-')||*p!='=')bad("bad assignment");
        p++;
    }
    b=expression();
    if(op=='='){
        if(strlen(b)>47)bad("value too long");
        if(a!=b)strcpy(a,b);
    }else{
        n=atoi(b);itoa(atoi(a)+(op=='+'?n:-n),a,10);
    }
}
static char *patterns[16],*actions[16];
static u8 phases[16],rules;
#ifdef __llvm__
/* BEGIN/END-only programs need fields only for the final record. */
static u8 eachRecord, pendingFields;
#endif
static char *scan(char *s,char delim){
    while(*s){
        if(*s==delim)return s;
        if(*s=='"'){
            s++;
            while(*s&&*s!='"'){if(*s==92&&s[1])s++;s++;}
            if(!*s)bad("missing quote");
        }else if(delim=='{'&&*s==10)return s;
        s++;
    }
    return s;
}
static void parse(void){
    char *s=script,*q;
    while(*s){
        while(*s&&(*s<=' '||*s==';'))s++;
        if(!*s)break;
        if(*s=='#'){while(*s&&*s!=10)s++;continue;}
        if(rules==16)bad("rule limit");
        p=s;
        if(word("BEGIN"))phases[rules]=1;
        else if(word("END"))phases[rules]=2;
#ifdef __llvm__
        if(!phases[rules])eachRecord=1;
#endif
        patterns[rules]=p;q=scan(p,'{');
        if(*q=='{'){
            *q++=0;actions[rules]=q;s=scan(q,'}');
            if(!*s)bad("missing }");
            *s++=0;
        }else{s=q;if(*s)*s++=0;}
        rules++;
    }
}
static void run(u8 phase){
    u8 i,ok;
    skip=0;
    for(i=0;i<rules&&!skip;i++)if(phases[i]==phase){
        used=0;p=patterns[i];ws();ok=!*p||condition();ws();
        if(*p)bad("unsupported pattern");
        if(!ok)continue;
        p=actions[i];
        if(!p){puts80(recordText);continue;}
        while(*p){
            while(*p&&(*p<=' '||*p==';'))p++;
            if(!*p)break;
            used=0;statement();ws();
            if(skip||stop)return;
            if(*p&&*p!=';'&&*p!=10)bad("expected semicolon");
        }
    }
}
static void record(void){
    char *s=copy,*q;
#ifdef __llvm__
    nr++;
    if(!eachRecord && !strchr(recordText,separator) &&
       (separator!=32 || !strchr(recordText,9))){pendingFields=1;return;}
    pendingFields=0;
    strcpy(copy,recordText);
#else
    strcpy(copy,recordText);
    nr++;
#endif
    nf=0;
    if(separator==' ')s=space(s);
    if(*s)for(;;){
        if(nf==32)bad("field limit");
        field[++nf]=s;
        if(separator==' '){
            while(*s&&*s!=' '&&*s!=9)s++;
            if(!*s)break;
            q=s;*q++=0;s=space(q);if(!*s)break;
        }else{
            s=strchr(s,separator);if(!s)break;*s++=0;
        }
    }
    run(0);
}
static void process(char *name){
    u16 ino=0,i,n=0,k;
    u32 pos=0,total;
    char c;
    if(name&&strcmp(name,"-")){
        ino=vol->find(name);
        if(!ino)bad("no file");
        total=vol->size(ino);
    }else{
        if(!*os->input)return;
        total=*os->length;
    }
    while(pos<total&&!stop){
        if(ino){
            k=total-pos>512?512:total-pos;
            if(vol->read(ino,pos,data,k)!=k)bad("read error");
        }else if(total<=768||!pos){
            k=total<=768?total:256;if(k>512)k=512;
            if(total<=768&&pos)k=total-pos;
            memcpy(data,*os->input+(u16)pos,k);
        }else{
            k=total-pos>512?512:total-pos;
            if(!os->block(1,*os->swapBase+(*os->input==(u8*)0xa00?64:159)+((pos-256)>>9),data))bad("pipe read");
        }
        pos+=k;
        for(i=0;i<k&&!stop;i++){
            c=data[i];
            if(c==10){recordText[n]=0;record();n=0;}
            else if(c!=13){if(n==383)bad("record limit");recordText[n++]=c;}
        }
    }
    if(n&&!stop){recordText[n]=0;record();}
}
int program(int ac,char **av){
    u16 ino,n;
    char *s=os->arguments,*q;
    if(setjmp(abortAwk))return 2;
    if(!strncmp(s,"-F",2)){
        s=space(s+2);if(!*s)bad("missing separator");
        separator=*s++;s=space(s);
    }
    if(!strncmp(s,"-f ",3)){
        s=space(s+3);q=s;while(*s>' ')s++;
        if(*s)*s++=0;
        ino=vol->find(q);
        if(!ino||vol->size(ino)>1024)bad("missing script or over 1024 bytes");
        n=vol->size(ino);if(vol->read(ino,0,script,n)!=n)bad("script read");
    }else{
        q=strrchr(s,'}');
        if(q)q++;
        else{q=s;while(*q>' ')q++;}
        memcpy(script,s,q-s);s=q;
    }
    if(!*script)bad("usage: awk [-Fc] program | -f file [input ...]");
    field[0]=recordText;parse();run(1);s=space(s);
    if(!*s&&!stop)process(0);
    while(*s&&!stop){
        q=s;while(*s>' ')s++;
        if(*s)*s++=0;process(q);s=space(s);
    }
#ifdef __llvm__
    if(pendingFields){eachRecord=1;nr--;record();}
#endif
    stop=0;run(2);return 0;
}
