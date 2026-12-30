/* Compile-time strings share a pool instead of cutting each definition
 * into fixed slots. A macro can use up to eight named arguments.
 * Substitution preserves quoted strings and balanced parentheses. */
/* Native bootstrap keeps its original shared pool; the host-built
 * X80 pass uses fastalloc.h from 0.27.13 and stops at its output page. */
#ifdef __PCC65__
#define POOL162_SIZE 3568
#define pool162 ((char*)0xae00)
static u16 poolNext;
static char *macroalloc(u16 n)
{
    char *start=pool162+poolNext;
    if(!n||n>POOL162_SIZE-poolNext)die("macro pool full");
    poolNext+=n;
    return start;
}
#define macromark() poolNext
#define macrorelease(mark) (poolNext=(mark))
#elif defined(PCC_BRK32)
#define POOL162_SIZE 3520
static char pool162[POOL162_SIZE];
static u16 poolNext;
static char *macroalloc(u16 n)
{
    char *start=pool162+poolNext;
    if(!n||n>POOL162_SIZE-poolNext)die("macro pool full");
    poolNext+=n;
    return start;
}
#define macromark() poolNext
#define macrorelease(mark) (poolNext=(mark))
#else
#include "fastalloc.h"
/* The descriptor array grows upward in PCC_STATE. If the MAIN arena
 * fills, its strings and expansion frames may use the remaining
 * bytes of that same region, growing downward. Stable pointers and
 * the LIFO mark preserve macro expansion semantics. */
#define MACRO_END (PCC_STATE+0x4b0u)
static u16 macroTop=MACRO_END;
static char *macroalloc(u16 n)
{
    char *start;
    if(n&&macroTop==MACRO_END&&fastmark()<=0xbdffu&&n<=0xbdffu-fastmark()){
        start=fastalloc(n);
        if(start)return start;
    }
    if(!n||macroTop<(u16)(defs+count)||n>macroTop-(u16)(defs+count))
        die("macro arena exhausted");
    macroTop-=n;
    return (char*)macroTop;
}
static u16 macromark(void)
{
    return macroTop==MACRO_END?fastmark():macroTop;
}
static void macrorelease(u16 mark)
{
    if(mark<=MACRO_END)macroTop=mark;
    else {macroTop=MACRO_END;fastrelease(mark);}
}
#endif
static char *keep(s,n)
char *s;
u16 n;
{
    char *start=macroalloc(n+1);
    memcpy(start,s,n);start[n]=0;
    return start;
}
static PROC define(s)
char *s;
{
    char *e=endName(s),*start;
    u8 i=findMacro(s,e-s);
    if(e==s||i==NDEFS)die("macro name or limit");
    if(i==count){
#if !defined(__PCC65__) && !defined(PCC_BRK32)
        if((u16)(defs+count+1)>macroTop)die("macro descriptors");
#endif
        count++;
    }
    defs[i].name=keep(s,e-s);
    defs[i].params=0;
    if(*e=='('){
        start=++e;e=strchr(e,')');
        if(!e)die("macro parameters");
        defs[i].params=keep(start,e-start);e++;
    }
    e=skip(e);if(*e=='=')e++;
    defs[i].value=keep(e,strlen(e));
}
static PROC expand();
typedef struct {char *formal,*actual;u16 len,size;} Argument;
#ifdef __PCC65__
/* Eight packed argument descriptors, each four words. */
#define argBytes ((char*)(PCC_SOURCE+0x100u))
#define args162 ((Argument*)argBytes)
#else
static Argument args162[8];
#endif
static u8 nesting;
static char *quoted(s)
char *s;
{
    char quote=*s++;
    while(*s&&*s!=quote){
        if(*s==92&&s[1])s++;
        s++;
    }
    if(!*s)die("quoted argument");
    return s+1;
}
static char *invoke(i, s, depth)
u8 i;
char *s;
u8 depth;
{
    char *p=skip(defs[i].params),*body=defs[i].value,*end,*start,*out;
    u16 n=0,size,mark;
    u8 parens=0,k=0,stringify=0,space;
    if(nesting==2)die("nested macro");
    mark=macromark();nesting++;out=macroalloc(384);
    s=skip(s+1);
    while(*p){
        if(k==8)die("macro arguments");
        args162[k].formal=p;end=endName(p);
        if(p==end)die("formal parameter");
        args162[k].len=end-p;p=skip(end);
        args162[k].actual=s;
        while(*s){
            if(*s=='"'||*s==39){s=quoted(s);continue;}
            if(!parens&&(*s==','||*s==')'))break;
            if(*s=='(')parens++;
            if(*s==')')parens--;
            s++;
        }
        end=s;
        while(end>args162[k].actual&&isspace(end[-1]))end--;
        args162[k].size=end-args162[k].actual;k++;
        if(!*p)break;
        if(*p!=','||*s!=',')die("argument count");
        p=skip(p+1);s=skip(s+1);
    }
    if(*s!=')')die("macro closing )");
    while(*body){
        /* ## removes whitespace around the join and uses raw arguments.
         * # quotes a raw argument, normalizing whitespace outside literals. */
        if(body[0]=='#'&&body[1]=='#'){
            while(n&&isspace(out[n-1]))n--;
            body=skip(body+2);
            if(!n||!*body)die("macro paste");
            continue;
        }
        if(*body=='#'){stringify=1;body=skip(body+1);}
        start=body;
        if(*body=='"'||*body==39)end=quoted(body);
        else if(isalpha(*body)||*body=='_')end=endName(body);
        else end=body+1;
        size=end-body;
        for(i=0;i<k;i++)if(size==args162[i].len&&!strncmp(body,args162[i].formal,size)){
            start=args162[i].actual;size=args162[i].size;break;
        }
        if(stringify){
            char *limit=start+size,*quotedEnd;
            if(i==k)die("macro stringify");
            if(n>=383)die("macro expansion");
            out[n++]='"';space=0;
            while(start<limit){
                if(isspace(*start)){space=1;start++;continue;}
                if(space){if(n>=383)die("macro expansion");out[n++]=' ';space=0;}
                quotedEnd=(*start=='"'||*start==39)?quoted(start):start+1;
                while(start<quotedEnd){
                    if(n>=382)die("macro expansion");
                    if(*start=='"'||*start==92)out[n++]=92;
                    out[n++]=*start++;
                }
            }
            if(n>=383)die("macro expansion");
            out[n++]='"';stringify=0;
        }else{
            if(n+size>=384)die("macro expansion");
            memcpy(out+n,start,size);n+=size;
        }
        body=end;
    }
    out[n]=0;expand(out,depth+1);macrorelease(mark);nesting--;
    return s+1;
}
/* Small constant-expression evaluator for #if on the host-built driver.
 * The native bootstrap keeps the minimal implementation below.
 * Signed long arithmetic matches the supported target integer model.
 * Limit recursion so bad macro cycles cannot overflow the C stack. */
#ifndef __PCC65__
static long guardExpr(char **p,u8 level,u8 depth,u8 eval);
static long guardAtom(char **p,u8 depth,u8 eval)
{
    char *s=skip(*p),*end,*value;
    long n;
    u8 i,paren,base,digit;
    if(depth>12)die("guard recursion");
    if(*s=='!'||*s=='+'||*s=='-'||*s=='~'){
        char op=*s++;
        n=guardAtom(&s,depth+1,eval);
        *p=s;
        return op=='!'?!n:op=='-'?-n:op=='~'?~n:n;
    }
    if(*s=='('){
        s++;n=guardExpr(&s,0,depth+1,eval);s=skip(s);
        if(*s++!=')')die("guard closing )");
    }else if(isdigit(*s)){
        /* Explicitly consume zero: cc65 strtoul(base=0) can leave
         * its end pointer unchanged for a bare zero. */
        n=0;base=10;
        if(*s=='0'){
            base=8;s++;
            if(*s=='x'||*s=='X'){base=16;s++;if(!isxdigit(*s))die("guard hex");}
        }
        while(isxdigit(*s)){
            digit=isdigit(*s)?*s-'0':tolower(*s)-'a'+10;
            if(digit>=base)die("guard digit");
            n=n*base+digit;s++;
        }
        if(*s=='u'||*s=='U')s++;
        if(*s=='l'||*s=='L')s++;
        if(*s=='u'||*s=='U')s++;
    }else{
        end=endName(s);
        if(end==s)die("guard operand");
        if(end-s==7&&!strncmp(s,"defined",7)){
            s=skip(end);paren=*s=='(';
            if(paren)s=skip(s+1);
            end=endName(s);
            if(end==s)die("guard name");
            n=findMacro(s,end-s)<count;s=skip(end);
            if(paren&&*s++!=')')die("guard closing )");
        }else{
            i=findMacro(s,end-s);s=end;n=0;
            if(i<count&&!defs[i].params){
                value=defs[i].value;
                n=guardExpr(&value,0,depth+1,eval);
                if(*skip(value))die("guard macro");
            }
        }
    }
    *p=s;return n;
}
/* Return the operator and its precedence without a writable pointer
 * table. Precedence climbing avoids six recursive calls per atom. */
static u8 guardOp(char *s,u8 *width,u8 *prec)
{
    *width=1;
    switch(*s){
    case '|': if(s[1]=='|'){*width=2;*prec=1;return 1;}*prec=3;return 12;
    case '&': if(s[1]=='&'){*width=2;*prec=2;return 2;}*prec=5;return 13;
    case '^': *prec=4;return 14;
    case '=': if(s[1]=='='){*width=2;*prec=6;return 3;}break;
    case '!': if(s[1]=='='){*width=2;*prec=6;return 4;}break;
    case '<': *prec=7;
        if(s[1]=='='){*width=2;return 5;}
        if(s[1]=='<'){*width=2;*prec=8;return 15;}return 7;
    case '>': *prec=7;
        if(s[1]=='='){*width=2;return 6;}
        if(s[1]=='>'){*width=2;*prec=8;return 16;}return 8;
    case '+': *prec=9;return 9;
    case '-': *prec=9;return 10;
    case '*': *prec=10;return 11;
    case '/': *prec=10;return 17;
    case '%': *prec=10;return 18;
    }
    *prec=0;return 0;
}
static long guardExpr(char **p,u8 level,u8 depth,u8 eval)
{
    char *s;
    u8 op,width,prec,rhs;
    long a,b,c;
    a=guardAtom(p,depth,eval);
    for(;;){
        s=skip(*p);
        op=guardOp(s,&width,&prec);
        if(!op||prec<level)break;
        *p=s+width;
        /* Parse both operands for syntax, but never perform arithmetic
         * in the branch skipped by a logical short circuit. */
        rhs=eval;
        if(op==1&&a)rhs=0;
        if(op==2&&!a)rhs=0;
        b=guardExpr(p,prec+1,depth+1,rhs);
        if(!eval)continue;
        switch(op){
        case 1:a=a||b;break;case 2:a=a&&b;break;
        case 3:a=a==b;break;case 4:a=a!=b;break;
        case 5:a=a<=b;break;case 6:a=a>=b;break;
        case 7:a=a<b;break;case 8:a=a>b;break;
        case 9:a=a+b;break;case 10:a=a-b;break;
        case 11:a=a*b;break;
        case 12:a=a|b;break;case 13:a=a&b;break;case 14:a=a^b;break;
        case 15:case 16:
            if(b<0||b>=32)die("guard shift");
            if(op==15)a=(long)((unsigned long)a<<(u8)b);
            else a=a>>(u8)b;
            break;
        case 17:case 18:
            if(!b)die("guard division by zero");
            if(op==17)a=a/b;else a=a%b;
            break;
        }
    }
    if(!level&&*s=='?'){
        *p=s+1;b=guardExpr(p,0,depth+1,eval&&a!=0);
        s=skip(*p);if(*s!=':')die("guard colon");
        *p=s+1;c=guardExpr(p,0,depth+1,eval&&a==0);
        a=a?b:c;
    }
    return a;
}
static u8 guard(char *s)
{
    long n=guardExpr(&s,0,0,1);
    if(*skip(s))die("guard operator");
    return n!=0;
}
#else
/* Evaluate simple guards. Parse && groups before combining with ||. */
static u8 guard(s)
char *s;
{
    char *end;
    u8 result=0,group=1,invert,yes,bracket;
    for(;;){
        s=skip(s);invert=*s=='!';
        if(invert)s=skip(s+1);
        if(!strncmp(s,"defined",7)){
            s=skip(s+7);bracket=*s=='(';
            if(bracket)s=skip(s+1);
            end=endName(s);
            if(end==s)die("guard name");
            yes=findMacro(s,end-s)<count;s=skip(end);
            if(bracket&&*s++!=')')die("guard closing )");
        }else if(isdigit(*s)){
            yes=strtoul(s,&end,0)!=0;s=end;
        }else die("unsupported #if");
        group&=yes^invert;s=skip(s);
        if(!*s)return result|group;
        if(!strncmp(s,"||",2)){result|=group;group=1;}
        else if(strncmp(s,"&&",2))die("guard operator");
        s+=2;
    }
}

#endif
