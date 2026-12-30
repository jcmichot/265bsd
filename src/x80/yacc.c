/* A bounded SLR(1) generator. Items are dot positions in the concatenated
 * right-hand sides. State sets are bitmaps, one bit per position. */
#include "generator.h"
#define NS 32
#define NR 24
#define NI 96
#define NT 16
#define NST 40
static char names[NS][14],*body[NR],*end[NR];
static u8 lhs[NR],base[NR],rhs[NI],owner[NI],prec[NS],assoc[NS],priority[NR];
static u8 nonterm[NS],nullable[NS],state[NST][12],tmp[12],go[NS];
static u16 code[NS],first[NS],follow[NS];
static u8 symbols=2,nrules=1,items=2,states=1,level,start,defines;
static int row[NS];
static u8 symbol(void){
    char *s=cur;
    u8 i,n;
    u16 c=0;
    if(*cur==39){
        cur++;
        if(*cur=='\\'){
            cur++;c=*cur;
            if(c=='n')c=10;
            if(c=='t')c=9;
        }else c=*cur;
        if(!c||*++cur!=39)fail("bad literal");
        cur++;
    }else{
        while((*cur>='A'&&*cur<='Z')||(*cur>='a'&&*cur<='z')||
              (*cur>='0'&&*cur<='9')||*cur=='_')cur++;
    }
    n=cur-s;
    if(!n||n>13)fail("expected symbol (1..13 bytes)");
    for(i=2;i<symbols;i++)if(strlen(names[i])==n&&!strncmp(s,names[i],n))return i;
    if(i==NS)fail("symbol limit");
    memcpy(names[i],s,n);code[i]=c;
    return symbols++;
}
static void declarations(char *p){
    u8 a,i;
    char *q;
    u16 next=257;
    while(*p){
        q=strchr(p,10);
        if(q)*q++=0;
        cur=p;
        while(*cur>' ')cur++;
        if(*cur)*cur++=0;
        a=0;
        if(!strcmp(p,"%left"))a=1;
        else if(!strcmp(p,"%right"))a=2;
        else if(!strcmp(p,"%nonassoc"))a=3;
        else if(!strcmp(p,"%start"))a=4;
        else if(strcmp(p,"%token"))fail("unsupported declaration");
        if(a&&a<4)level++;
        while(*(cur=blank(cur))){
            if(*cur==','){cur++;continue;}
            i=symbol();
            if(a==4){start=i;continue;}
            if(!code[i])code[i]=next++;
            cur=blank(cur);
            if(*cur>='0'&&*cur<='9'){
                code[i]=atoi(cur);
                while(*cur>='0'&&*cur<='9')cur++;
            }
            if(a){prec[i]=level;assoc[i]=a;}
        }
        p=q?blank(q):"";
    }
}
static void grammar(void){
    u8 l,x;
    while(*(cur=blank(cur))){
        l=symbol();nonterm[l]=1;
        if(!start)start=l;
        cur=blank(cur);
        if(*cur!=':')fail("missing colon");
        do{
            cur++;
            if(nrules==NR)fail("production limit");
            lhs[nrules]=l;base[nrules]=items;
            for(;;){
                cur=blank(cur);
                if(items==NI)fail("item limit");
                owner[items]=nrules;
                if(*cur=='|'||*cur==';'||*cur=='{')break;
                if(!strncmp(cur,"%prec ",6)){
                    cur=blank(cur+6);priority[nrules]=prec[symbol()];continue;
                }
                x=symbol();rhs[items++]=x;
                if(code[x])priority[nrules]=prec[x];
            }
            items++;
            if(*cur=='{'){body[nrules]=action();end[nrules]=cur;cur=blank(cur);}
            nrules++;
        }while(*cur=='|');
        if(*cur!=';')fail("missing semicolon");
        cur++;
    }
    if(!nonterm[start])fail("bad start symbol");
    rhs[0]=start;lhs[0]=1;nonterm[1]=1;
}
static void tokens(void){
    u8 i;
    for(i=2;i<symbols;i++)if(!nonterm[i]&&names[i][0]!=39){
        gen("#define ");gen(names[i]);ch(' ');num(code[i]);ch(10);
    }
}
static void sets(void){
    u8 i,r,x,l,n=1,changed;
    u16 mask,old;
    first[0]=1;follow[start]=1;
    for(i=2;i<symbols;i++)if(!nonterm[i]){
        if(!code[i])fail("undefined nonterminal");
        if(n==NT)fail("terminal limit");
        mask=1u<<n;first[i]=mask;n++;
    }
    do{
        changed=0;
        for(r=1;r<nrules;r++){
            l=lhs[r];old=first[l];
            for(i=base[r];(x=rhs[i])!=0;i++){
                first[l]|=first[x];
                if(!nullable[x])break;
            }
            if(!x&&!nullable[l]){nullable[l]=1;changed=1;}
            if(old!=first[l])changed=1;
        }
    }while(changed);
    do{
        changed=0;
        for(r=1;r<nrules;r++){
            mask=follow[lhs[r]];
            i=(r+1==nrules?items:base[r+1])-1;
            while(i>base[r]){
                x=rhs[--i];
                if(nonterm[x]){
                    old=follow[x];follow[x]|=mask;
                    if(old!=follow[x])changed=1;
                }
                if(!nullable[x])mask=0;
                mask|=first[x];
            }
        }
    }while(changed);
}
static u8 bit(u8 *s,u8 i){return s[i>>3]&(1<<(i&7));}
static void add(u8 i){tmp[i>>3]|=1<<(i&7);}
static u8 closure(void){
    u8 i,x,r,changed;
    do{
        changed=0;
        for(i=0;i<items;i++)if(bit(tmp,i)){
            x=rhs[i];
            if(nonterm[x])for(r=1;r<nrules;r++)if(lhs[r]==x&&!bit(tmp,base[r])){
                add(base[r]);changed=1;
            }
        }
    }while(changed);
    for(i=1;i<states;i++)if(!memcmp(tmp,state[i],12))return i;
    if(states==NST)fail("state limit");
    memcpy(state[i],tmp,12);return states++;
}
/* Positive actions shift or goto, negative actions reduce, 100 accepts. */
static void tables(void){
    u8 s,i,x,r,t,a,b;
    add(0);closure();
    gen("yygo(s,t) int s,t; {char *p;int k;k=0;\n");
    for(x=0;x<symbols;x++)if(x!=1){
        gen("if(t==");num(nonterm[x]?-(int)x:code[x]);
        gen(")k=");num(x+65);gen(";\n");
    }
    gen("if(!k)return 0;p=\"\";\n");
    for(s=1;s<states;s++){
        memset(row,0,sizeof(row));
        memset(go,0,NS);
        for(i=0;i<items;i++)if(bit(state[s],i))go[rhs[i]]=1;
        for(x=2;x<symbols;x++)if(go[x]){
            memset(tmp,0,12);
            for(i=0;i<items;i++)if(rhs[i]==x&&bit(state[s],i))add(i+1);
            row[x]=closure();
        }
        for(i=0;i<items;i++)if(bit(state[s],i)&&!rhs[i]){
            r=owner[i];
            if(!r){row[0]=100;continue;}
            for(t=0;t<symbols;t++)if(!nonterm[t]&&(first[t]&follow[lhs[r]])){
                if(row[t]<0)continue;
                if(row[t]){
                    a=priority[r];b=prec[t];
                    if(!a||!b||a<b||(a==b&&assoc[t]==2))continue;
                    if(a==b&&assoc[t]==3){row[t]=0;continue;}
                }
                row[t]=-(int)r;
            }
        }
        /* Printable pairs encode symbol and signed action. */
        gen("if(s==");num(s);gen(")p=\"");
        for(x=0;x<symbols;x++)if(row[x]){
            ch(x+65);
            a=row[x]==100?110:row[x]+64;
            if(a==92)ch(92);
            ch(a);
        }
        gen("\";\n");
    }
    gen("while(*p){if(*p==k)return p[1]-64;p+=2;}return 0;}\n");
}
static void parser(void){
    u8 r,n;
    char *p;
    gen("int yyss[48],yyvs[48],yylval,yyval;\n"
        "yyparse(){int sp,t,a,g;sp=0;yyss[0]=1;t=yylex();\n"
        "while(1){if(t<0)t=0;a=yygo(yyss[sp],t);if(a==46)return 0;\n"
        "if(!a||sp>=46){yyerror(\"syntax error\");return 1;}\n"
        "if(a>0){sp++;yyss[sp]=a;yyvs[sp]=yylval;t=yylex();}\nelse{\n");
    for(r=1;r<nrules;r++){
        n=(r+1==nrules?items:base[r+1])-base[r]-1;
        gen("if(a==");num(-(int)r);gen("){sp-=");num(n);
        gen(";yyval=yyvs[sp+1];\n");
        p=body[r];
        while(p&&p<end[r]){
            if(*p!='$')ch(*p++);
            else if(*++p=='$'){p++;gen("yyval");}
            else if(*p>='1'&&*p<='9'&&*p-'0'<=n){
                gen("yyvs[sp+");ch(*p++);ch(']');
            }else fail("bad value reference");
        }
        gen("\ng=");num(-(int)lhs[r]);
        gen(";}\n");
    }
    gen("yyss[sp+1]=yygo(yyss[sp],g);sp++;yyvs[sp]=yyval;}}return 1;}\n");
}
int program(int ac,char **av){
    char *p,*rules;
    if(setjmp(abortGen))return 2;
    if(ac>1&&!strcmp(av[1],"-d")){defines=1;av++;ac--;}
    if(ac!=2 && !(ac==1 && *os->input))fail("usage: yacc [-d] file.y");
    if(defines&&vol->find("y.tab.h"))fail("output exists");
    startFile("y.tab.c");
    p=loadSpec(av[1]);rules=cur;
    declarations(p);cur=rules;grammar();sets();tokens();tables();parser();
    gen(post);drain();
    if(defines){startFile("y.tab.h");tokens();drain();}
    return 0;
}
