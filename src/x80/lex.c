/* Generate a line-buffered scanner. Each rule advances a candidate
 * length. Strict comparison preserves specification order on ties. */
#include "generator.h"
static char *names[16],*patterns[16],*acts[24],*ends[24];
static u8 defs,rules;
static char *lineEnd(char *s){
    while(*s&&*s!=10)s++;
    if(*s)*s++=0;
    return s;
}
static int literal(char **pp){
    char *p=*pp;
    int c=*p++;
    if(c=='\\'){
        c=*p++;
        if(c=='n')c=10;
        if(c=='t')c=9;
        if(c=='r')c=13;
    }
    if(!c)fail("incomplete escape");
    *pp=p;return c;
}
static void test(int c){gen("c==");num(c);}
static void atom(char **pp,u8 quoted){
    char *p=*pp;
    int a,b;
    u8 neg;
    if(!quoted&&*p=='.'){gen("c!=10");p++;}
    else if(!quoted&&*p=='['){
        p++;neg=*p=='^';if(neg){p++;ch('!');}
        ch('(');
        if(*p==']')fail("empty class");
        while(*p!=']'){
            a=literal(&p);
            if(*p=='-'&&p[1]!=']'){
                p++;b=literal(&p);
                gen("(c>=");num(a);gen("&&c<=");num(b);ch(')');
            }else test(a);
            if(*p!=']')gen("||");
        }
        p++;ch(')');
    }else test(literal(&p));
    *pp=p;
}
static char *expandDef(char *p){
    u8 i;
    char *q=strchr(++p,'}');
    if(!q)fail("bad definition");
    *q=0;
    for(i=0;i<defs;i++)if(!strcmp(p,names[i]))return patterns[i];
    fail("unknown definition");return 0;
}
static void pattern(void){
    char *p=cur,*resume=0;
    u8 quoted=0;
    gen("n=0; ok=1;\n");
    while(*p&&(quoted||*p>' ')){
        if(*p=='"'){quoted=!quoted;p++;continue;}
        if(!quoted&&*p=='{'){
            if(resume)fail("nested definition");
            resume=strchr(p,'}');
            p=expandDef(p);resume++;
            if(!*p||*p=='{')fail("bad definition");
        }
        if(!quoted&&strchr("|()^$/*+?",*p))fail("unsupported pattern operator");
        gen("if(ok){i=n;while(n<yylen){c=yybuf[n];if(!(");
        atom(&p,quoted);
        if(resume&&!*p){p=resume;resume=0;}
        gen("))break;n++;");
        if(quoted||(*p!='*'&&*p!='+'))gen("break;");
        gen("}");
        if(quoted||(*p!='*'&&*p!='?'))gen("if(n==i)ok=0;");
        if(!quoted&&*p&&strchr("*+?",*p))p++;
        gen("}\n");
    }
    if(quoted||!*p||*p==10)fail("missing action");
    cur=blank(p);
    gen("if(ok&&n>best){best=n;rule=");num(rules);gen(";}\n");
}
/* If every rule consumes exactly one character, the token with the
 * highest priority is the first matching rule. Omit the lookahead
 * buffer and its copy loops entirely in this case. */
static u8 singleByte(void){
    char *p,*saved=cur;
    while(*(cur=blank(cur))){
        p=cur;
        if(*p=='['){
            p=strchr(p,']');
            if(!p)goto general;
        }else if(*p==92&&p[1])p++;
        else if(strchr("{}\"|()^$/*+?",*p))goto general;
        p++;
        if(*p!=' '&&*p!=9)goto general;
        cur=blank(p);
        if(*cur=='{')action();else while(*cur&&*cur!=10)cur++;
    }
    cur=saved;return 1;
general:
    cur=saved;return 0;
}
static void fastScanner(void){
    char *a;
    gen("char yytext[2];int yyleng;\nyylex(){int c;while(1){"
        "c=getchar();if(c<0)return 0;yytext[0]=c;yytext[1]=0;yyleng=1;\n");
    while(*(cur=blank(cur))){
        if(rules++==24)fail("rule limit");
        gen("if(");atom(&cur,0);gen("){");
        a=cur=blank(cur);
        if(*cur=='{')action();else while(*cur&&*cur!=10)cur++;
        if(!strncmp(a,"ECHO",4))gen("putchar(c);");
        else while(a<cur)ch(*a++);
        gen("}else ");
    }
    gen("putchar(c);\n}return 0;}\n");gen(post);drain();
}
int program(int ac,char **av){
    char *p,*q;
    u8 i;
    if(setjmp(abortGen))return 2;
    if(ac>1&&!strcmp(av[1],"-t")){stdoutMode=1;av++;ac--;}
    if(ac!=2 && !(ac==1 && *os->input))fail("usage: lex [-t] file.l");
    startFile("lex.yy.c");
    p=loadSpec(av[1]);
    while(*p){
        if(defs==16)fail("definition limit");
        names[defs]=p;
        while(*p>' ')p++;
        if(!*p||*p==10)fail("definition expected");
        *p++=0;patterns[defs++]=blank(p);p=blank(lineEnd(p));
    }
    if(singleByte()){fastScanner();return 0;}
    gen("char yytext[129],yybuf[129];\nint yyleng,yylen;\n"
         "yylex(){int n,c,i,ok,best,rule;\nwhile(1){\n"
         "if(!yylen){while(yylen<128){c=getchar();if(c<0)break;"
         "yybuf[yylen++]=c;if(c==10)break;}if(!yylen)return 0;}\n"
         "best=0;rule=0;\n");
    while(*(cur=blank(cur))){
        if(rules==24)fail("rule limit");
        rules++;pattern();
        acts[rules-1]=cur;
        if(*cur=='{')action();else while(*cur&&*cur!=10)cur++;
        ends[rules-1]=cur;
    }
    gen("if(!best)best=1;yyleng=best;\n"
         "memcpy(yytext,yybuf,best);yytext[best]=0;\n"
         "yylen-=best;memcpy(yybuf,yybuf+best,yylen);\n"
         "if(!rule)putchar(yytext[0]);\n");
    for(i=0;i<rules;i++){
        gen("if(rule==");num(i+1);gen("){");
        p=acts[i];q=ends[i];
        if(q-p>=4&&!strncmp(p,"ECHO",4))gen("for(i=0;i<best;i++)putchar(yytext[i]);");
        else while(p<q)ch(*p++);
        gen("}\n");
    }
    gen("}return 0;}\n");gen(post);drain();return 0;
}
