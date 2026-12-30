/* Lexical pass for expressions which need more space than the LALR window.
 * Never retain pointers to this program after chaining back to the parser. */
#include "../x80/abi.h"
#include <stdlib.h>
#include "../out/arrays205.inc"
static Xapi *os;
static BashFrame *frame;
static char **words;
static u8 *types,count,bad;
static char buf[160];
static u8 len;
static void append(char c){
    if(len>=154){bad=1;return;}
    buf[len++]=c;
    buf[len]=0;
}
static void add(const char *s){while(*s)append(*s++);}
static char *save(char *s){
    u16 n=strlen(s)+1;
    char *result=frame->end;
    if(n>frame->limit-result){bad=1;return 0;}
    frame->end+=n;
    return strcpy(result,s);
}
static u8 alpha(char c){
    return c=='_'||(c>='a'&&c<='z')||(c>='A'&&c<='Z');
}
static u8 digit(char c){return c>='0'&&c<='9';}
static char *identifier(char *s){
    if(alpha(*s))while(alpha(*s)||digit(*s))s++;
    return s;
}
/* Numeric order is independent of the order of shell variable slots. */
static void arrayWords(char *name,u8 n,char mode){
    ARRAY a;
    ARRAY_ELEMENT *p;
    char *s,number[8];
    u8 i;
    int index;
    if(n>46){bad=1;return;}
    available=0;
    a.head=array_create_element(-1,0);
    a.head->prev=a.head->next=a.head;
    a.max_index=-1;a.num_elements=0;
    for(i=0;i<24;i++){
        if(os->attributes[i]==2)continue;
        s=os->bindings+48*i;
        if(strncmp(s,name,n)||s[n]!='[')continue;
        s+=n+1;
        if(!digit(*s))continue;
        index=atoi(s);
        while(digit(*s))s++;
        if(s[0]==']'&&s[1]=='='&&index>=0)array_insert(&a,index,s+2);
    }
    if(mode=='#'){add(utoa(a.num_elements,number,10));return;}
    for(p=a.head->next;p!=a.head;p=p->next){
        if(p!=a.head->next)append(' ');
        if(mode=='!')add(utoa(p->ind,number,10));
        else {
            s=array_reference(&a,p->ind);
            while(*s)append(*s++|128);
        }
    }
}
/* Turn bare arithmetic identifiers into deferred shell expansions.
 * Keep evaluation inside the loop, including each trip through its test. */
static void numeric(char *s){
    char *end;
    while(*s){
        if(alpha(*s)){
            end=identifier(s);
            add("${");
            while(s<end)append(*s++);
            add(":-0}");
        }else if(*s=='$' && alpha(s[1]))s++;
        else append(*s++);
    }
}
enum { MATCH_ANY, MATCH_BEG, MATCH_END, MATCH_TYPEMASK, MATCH_GLOBREP };
static char replacement[155];
#define match_pattern_char(p,s) (*(p)=='*'||*(p)=='?'||*(p)==*(s))
static u8 globMatch(char *pat,char *s){
    char *star=0,*retry=0;
    while(*s){
        if(*pat=='*'){star=++pat;retry=s;continue;}
        if(*pat=='?'||*pat==*s){pat++;s++;continue;}
        if(!star)return 0;
        pat=star;s=++retry;
    }
    while(*pat=='*')pat++;
    return !*pat;
}
#include "../out/sub205.inc"

/* Do not leave an inserted dollar or wildcard active on a subsequent pass. */
static char *substitute(char *name,char *slash){
    char *end=strchr(slash,'}'),*pat=slash+1,*rep,*v,*result;
    u8 i,n=slash-name,flags=0;
    if(!end){bad=1;return slash;}
    *end=0;
    if(*pat=='/'){flags=MATCH_GLOBREP;pat++;}
    else if(*pat=='#'){flags=MATCH_BEG;pat++;}
    else if(*pat=='%'){flags=MATCH_END;pat++;}
    rep=strchr(pat,'/');
    if(rep)*rep++=0;
    else rep=end;
    if(n<=46)for(i=0;i<24;i++){
        v=os->bindings+48*i;
        if(os->attributes[i]==2||strncmp(name,v,n)||v[n]!='=')continue;
        result=pat_subst(v+n+1,pat,rep,flags);
        if(!result)bad=1;
        else while(*result)append(*result++|128);
        break;
    }
    return end+1;
}

static void rewrite(u8 i){
    char *s=words[i],*end,*name,mode,c;
    u8 depth,changed=0;
    len=0;buf[0]=0;
    while(*s&&!bad){
        if(*s==36 && s[1]=='{'){
            name=s+2;mode=0;
            if(*name=='!'||*name=='#')mode=*name++;
            end=identifier(name);
            if(!mode&&end>name&&*end=='/'){
                s=substitute(name,end);changed=1;continue;
            }
            if(end>name&&(*end=='[')&&(end[1]=='@'||end[1]=='*')&&!strncmp(end+2,"]}",2)){
                arrayWords(name,end-name,mode);
                s=end+4;changed=1;continue;
            }
        }
        if(!strncmp(s,"$((",3)){
            add("$((");name=s+=3;depth=0;
            while(*s){
                if(*s=='(')depth++;
                if(*s==')'){if(!depth)break;depth--;}
                s++;
            }
            if(*s!=')'||s[1]!=')'){bad=1;return;}
            c=*s;*s=0;numeric(name);*s=c;
            add("))");s+=2;changed=1;continue;
        }
        append(*s++);
    }
    if(changed&&!bad)words[i]=save(buf);
}
/* Replace one token range. The terminator moves with the tail. */
static void resize(u8 at,u8 remove,u8 insert){
    u8 n=count-at-remove+1;
    if(count-remove+insert>94){bad=1;return;}
    memmove(words+at+insert,words+at+remove,n*sizeof(char*));
    memmove(types+at+insert,types+at+remove,n);
    count=count-remove+insert;
}
static void word(u8 at,char *s){
    types[at]=1;words[at]=save(s);
}
static void separator(u8 at){
    types[at]=10;words[at]=frame->end;
}
static char *expression(u8 a,u8 b){
    len=0;buf[0]=0;
    for(;a<b;a++){
        switch(types[a]){
        case 1:add(words[a]);break;
        case 2:add("&&");break;
        case 3:add("||");break;
        case 5:append('|');break;
        case 11:append('<');break;
        case 12:append('>');break;
        case 13:add(">>");break;
        case 14:append('&');break;
        case 17:append(')');break;
        case 18:append('(');break;
        default:bad=1;return 0;
        }
    }
    return save(buf);
}
static char *assignment(char *s){
    char *end=identifier(s),*p=s;
    if(s==end){bad=1;return 0;}
    len=0;buf[0]=0;
    while(p<end)append(*p++);
    add("=$((");
    if(*end=='=')numeric(end+1);
    else if(!strcmp(end,"++")||!strcmp(end,"--")||
            ((*end=='+'||*end=='-')&&end[1]=='=')){
        add("${");p=s;while(p<end)append(*p++);
        add(":-0}");append(*end);
        if(end[1]=='=')numeric(end+2);else append('1');
    }else{bad=1;return 0;}
    add("))");
    return save(buf);
}
static char *testWord(char *s){
    len=0;buf[0]=0;add("/usr/local/bin/b2e -t ");numeric(s);
    return save(buf);
}
/* Translate integer predicates to the scheduled arithmetic evaluator.
 * The operands use Bash arithmetic names, including bare identifiers. */
static void condition(u8 start){
    static const char *names[]={"-lt","-le","-eq","-ne","-ge","-gt"};
    static const char *operators[]={"<","<=","==","!=",">=",">"};
    u8 j=start+1,k,width;
    char *op,*code;
    if(start&&types[start-1]==1&&strcmp(words[start-1],"if")&&
       strcmp(words[start-1],"while")&&strcmp(words[start-1],"until")&&
       strcmp(words[start-1],"elif")&&strcmp(words[start-1],"!"))return;
    while(j<count&&types[j]==1&&strcmp(words[j],"]]"))j++;
    if(j==count||types[j]!=1)return;
    width=j-start;
    if(width==2 || (width==3 && (!strcmp(words[start+1],"-z")||
                                  !strcmp(words[start+1],"-n")))){
        k=width==3&&!strcmp(words[start+1],"-z");
        code=words[j-1];
        resize(start,width+1,5);
        if(bad)return;
        words[start+1]=code;types[start+1]=1;
        word(start+2,k?"==":"!=");word(start+3,"");word(start+4,"]]");
    }else if(width==3 && words[start+1][0]=='-' &&
             words[start+1][1] && strchr("adefrswx",words[start+1][1]) && !words[start+1][2]){
        word(start,"/bin/test");
        resize(j,1,0);
    }else if(width==4){
        op=words[start+2];
        for(k=0;k<6;k++)if(!strcmp(op,names[k])){
            len=0;buf[0]=0;append('(');add(words[start+1]);
            append(')');add(operators[k]);append('(');add(words[start+3]);append(')');
            code=save(buf);
            if(bad)return;
            resize(start,5,1);
            words[start]=testWord(code);
            return;
        }
    }
}

static void arithmetic(u8 start){
    u8 i=start+2,depth=0,a=0,b=0,j;
    char *init,*test,*step,*s;
    while(i<count){
        if(types[i]==18)depth++;
        if(types[i]==17){if(!depth)break;depth--;}
        if(types[i]==10){if(a)b=i;else a=i;}
        i++;
    }
    if(i+1>=count||types[i+1]!=17){bad=1;return;}
    if(!a){
        s=expression(start+2,i);
        if(bad)return;
        j=identifier(s)-s;
        if(j && ((s[j]=='=' && s[j+1]!='=')||s[j]=='+'||s[j]=='-') &&
           (s[j]=='=' || s[j+1]=='=' || s[j+1]==s[j])){
            init=assignment(s);
            if(bad)return;
            resize(start,i+2-start,3);
            words[start]=init;types[start]=1;separator(start+1);
            s[j]=0;words[start+2]=testWord(s);types[start+2]=1;
        }else{
            resize(start,i+2-start,1);
            words[start]=testWord(s);types[start]=1;
        }
        return;
    }
    if(!b||!start||types[start-1]!=1||strcmp(words[start-1],"for")){bad=1;return;}
    init=expression(start+2,a);
    test=expression(a+1,b);
    step=expression(b+1,i);
    if(bad)return;
    init=assignment(init);test=testWord(test);step=assignment(step);
    if(bad)return;
    /* Lower a single complete arithmetic loop. Reject ambiguous nesting. */
    for(j=i+2;j<count;j++){
        if(types[j]!=1)continue;
        if(!strcmp(words[j],"done"))break;
        if(!strcmp(words[j],"for")||!strcmp(words[j],"while")||
           !strcmp(words[j],"until")||!strcmp(words[j],"continue")){bad=1;return;}
    }
    if(j==count||types[j-1]!=10){bad=1;return;}
    resize(j,0,2);if(bad)return;
    words[j]=step;types[j]=1;separator(j+1);
    resize(start-1,i+3-start,4);if(bad)return;
    words[start-1]=init;types[start-1]=1;separator(start);
    word(start+1,"while");words[start+2]=test;types[start+2]=1;
}
/* Translate a literal list into individual assignments. Replacing a
 * sparse list also clears any older elements not present in the new list. */
static void compound(u8 start){
    char *name=words[start],*s,index[8],*items[24];
    u8 n=identifier(name)-name,i,k=0,end=start+2,remove=0;
    if(!n||n>40||strcmp(name+n,"="))return;
    if(start){bad=1;return;}
    name[n]=0;
    while(end<count&&types[end]==1){
        if(k==24){bad=1;return;}
        len=0;buf[0]=0;
        add(name);append('[');add(utoa(k,index,10));add("]=");add(words[end++]);
        items[k++]=save(buf);
    }
    if(end>=count||types[end]!=17||end+1!=count||bad){bad=1;return;}
    len=0;buf[0]=0;add("unset");
    for(i=3;i<23;i++){
        s=os->bindings+48*i;
        if(os->attributes[i]==2||strncmp(name,s,n)||s[n]!='[')continue;
        append(' ');
        while(*s&&*s!='=')append(*s++);
        remove=1;
    }
    if(bad)return;
    count=0;
    if(remove){word(count++,buf);separator(count++);}
    for(i=0;i<k;i++){
        words[count]=items[i];types[count++]=1;
    }
    types[count]=0;
}

u8 entry(Xapi *api){
    u8 i;
    os=api;frame=os->shell;
    if(frame->parsing!=2)return 1;
    words=frame->words;types=frame->types;count=frame->count;
    for(i=0;i<count&&!bad;i++)
        if(types[i]==1)rewrite(i);
    for(i=0;i+1<count&&!bad;i++)
        if(types[i]==1&&!strcmp(words[i],"[["))condition(i);
        else if(types[i]==18&&types[i+1]==18)arithmetic(i);
        else if(types[i]==1&&types[i+1]==18)compound(i);
    if(bad){frame->error=1;return 1;}
    frame->count=count;
    frame->parsing=3;
    os->command="/lib/bash205";
    os->monitor->m->refresh=7;
    return 0;
}
