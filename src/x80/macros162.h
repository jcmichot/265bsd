/* Compile-time strings share a pool instead of cutting each definition
 * into fixed slots. A macro can use up to eight named arguments.
 * Substitution preserves quoted strings and balanced parentheses. */
#ifdef __PCC65__
/* Banked driver modules end at $AE00. The fixed high window keeps
 * the macro dictionary and both expansion frames across calls. */
#define pool162 ((char*)0xae00)

#else
static char pool162[3568];
#endif
static u16 poolNext;
/* One MAIN arena. Nested expansions release their frames in LIFO order.
 * The native driver shares poolNext between its banked modules. */
static char *fastalloc(n)
u16 n;
{
    char *p=pool162+poolNext;
    if(!n||n>3568-poolNext)die("macro pool full");
    poolNext+=n;
    return p;
}
static char *keep(s, n)
char *s;
u16 n;
{
    char *start=fastalloc(n+1);
    memcpy(start,s,n);start[n]=0;
    return start;
}
static PROC define(s)
char *s;
{
    char *e=endName(s),*start;
    u8 i=findMacro(s,e-s);
    if(e==s||i==NDEFS)die("macro name or limit");
    if(i==count)count++;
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
#define argBytes ((char*)0xbd00)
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
    u16 n=0,size;
    u8 parens=0,k=0;
    if(nesting==2)die("nested macro");
    nesting++;out=fastalloc(384);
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
        args162[k].size=s-args162[k].actual;k++;
        if(!*p)break;
        if(*p!=','||*s!=',')die("argument count");
        p=skip(p+1);s=skip(s+1);
    }
    if(*s!=')')die("macro closing )");
    while(*body){
        start=body;
        if(*body=='"'||*body==39)end=quoted(body);
        else if(isalpha(*body)||*body=='_')end=endName(body);
        else end=body+1;
        size=end-body;
        for(i=0;i<k;i++)if(size==args162[i].len&&!strncmp(body,args162[i].formal,size)){
            start=args162[i].actual;size=args162[i].size;break;
        }
        if(n+size>=384)die("macro expansion");
        memcpy(out+n,start,size);n+=size;body=end;
    }
    out[n]=0;expand(out,depth+1);poolNext-=384;nesting--;
    return s+1;
}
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
