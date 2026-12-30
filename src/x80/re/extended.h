/* Research Unix V7 egrep.y, adapted for 265BSD. Keep its syntax tree
 * and cstate/follow algorithm. Compute the next set on demand instead
 * of allocating the original 128 x 128 transition matrix. */
#define MAXLIN 96
enum { DOT=128, CLASS, OR, CAT, STAR, PLUS, QUEST, FINAL, BOL, EOL };
static u8 name[MAXLIN],left[MAXLIN],right[MAXLIN],parent[MAXLIN];
static u8 tmpstat[MAXLIN],active[MAXLIN],initial[MAXLIN];
static u8 chars[8][16],lastNode,classes,depthRE;
static char *input;
static const u8 bitRE[]={1,2,4,8,16,32,64,128};

static u8 node(u8 op,u8 l,u8 r){
    if(lastNode>=MAXLIN-1)die("RE too long");
    lastNode++;
    name[lastNode]=op;
    left[lastNode]=l;
    right[lastNode]=r;
    parent[l]=parent[r]=lastNode;
    return lastNode;
}
static u8 enter(u8 op){return node(op,0,0);}
static u8 unary(u8 op,u8 d){return node(op,d,0);}
static void synerror(void){die("syntax error");}
static u8 cclenter(void){
    u8 c,d,i,neg=*input=='^',v=enter(CLASS);
    u8 *bits;
    if(classes==8)die("class limit");
    right[v]=classes;
    bits=chars[classes++];
    memset(bits,0,16);
    if(neg)input++;
    do{
        c=*input++;
        if(!c||c>=128)synerror();
        d=c;
        if(*input=='-'&&input[1]!=']'){
            d=input[1];
            if(d<c||d>=128)synerror();
            input+=2;
        }
        for(;c<=d;c++)bits[c>>3]|=bitRE[c&7];
    }while(*input!=']');
    input++;
    if(neg)for(i=0;i<16;i++)bits[i]^=255;
    return v;
}
/* Precedence levels from the yacc grammar. Balance long concatenations
 * to avoid exhausting the hardware stack in cstate(). */
static u8 exprRE(void);
static u8 atom(void){
    u8 c=*input++,v;
    switch(c){
    case '(':
        if(++depthRE>6)die("RE nesting");
        v=exprRE();
        if(*input++!=')')synerror();
        depthRE--;
        break;
    case '[':v=cclenter();break;
    case '.':v=enter(DOT);break;
    case '^':v=enter(BOL);break;
    case '$':v=enter(EOL);break;
    case '*':case '+':case '?':synerror();return 0;
    default:
        if(c=='\\')c=*input++;
        if(!c||c>=128)synerror();
        v=enter(c);
    }
    c=*input;
    if(c=='*'||c=='+'||c=='?'){
        input++;
        v=unary(c=='*'?STAR:c=='+'?PLUS:QUEST,v);
    }
    return v;
}
static u8 terms[MAXLIN],nt;
static u8 combine(u8 op,u8 base){
    u8 i,j;
    if(nt==base)synerror();
    while(nt>base+1){
        j=base;
        for(i=base;i<nt;i+=2)
            terms[j++]=i+1<nt?node(op,terms[i],terms[i+1]):terms[i];
        nt=j;
    }
    nt=base;
    return terms[base];
}
static u8 exprRE(void){
    u8 base=nt,b,v;
    for(;;){
        b=nt;
        while(*input&&*input!='|'&&*input!=')'&&*input!=10){
            v=atom();
            terms[nt++]=v;
        }
        v=combine(CAT,b);
        terms[nt++]=v;
        if(*input!='|'&&*input!=10)break;
        input++;
        if(!*input&&!depthRE)break;
    }
    return combine(OR,base);
}
/* Return zero for a nullable subtree, as in V7. */
static u8 cstate(u8 v){
    u8 b;
    if(!left[v]){tmpstat[v]=1;return 1;}
    if(!right[v]){
        if(!cstate(left[v]))return 0;
        return name[v]==PLUS;
    }
    if(name[v]==CAT)return cstate(left[v])||cstate(right[v]);
    b=cstate(right[v]);
    return cstate(left[v])&&b;
}
static void follow(u8 v){
    u8 p;
    while(v!=lastNode){
        p=parent[v];
        switch(name[p]){
        case STAR:case PLUS:cstate(v);break;
        case CAT:if(v==left[p]&&cstate(right[p]))return;break;
        case FINAL:tmpstat[lastNode]=1;return;
        }
        v=p;
    }
}
static void prepare(char *s){
    u8 v,i,p,n;
    input=s;
    lastNode=nt=classes=depthRE=0;
    if(*input=='|'||*input==10)input++;
    v=*input?exprRE():0;
    if(*input)synerror();
    unary(FINAL,v);
    parent[lastNode]=0;
    for(i=1;i<lastNode;i++){
        for(p=i,n=0;p;p=parent[p])if(++n>20)die("RE nesting");
    }
    memset(tmpstat,0,MAXLIN);
    if(!v||!cstate(v))tmpstat[lastNode]=1;
    memcpy(initial,tmpstat,MAXLIN);
}
static u8 accepts(char *s){
    u8 v,k,c=BOL;
    if(initial[lastNode])return 1;
    memcpy(active,initial,MAXLIN);
    for(;;){
        memcpy(tmpstat,initial,lastNode+1);
        for(v=1;v<lastNode;v++)if(active[v]){
            k=name[v];
            if(k==c||(c<128&&(k==DOT||
                (k==CLASS&&(chars[right[v]][c>>3]&(bitRE[c&7]))))))
                follow(v);
        }
        if(tmpstat[lastNode])return 1;
        if(c==EOL)return 0;
        memcpy(active,tmpstat,lastNode+1);
        c=*s?(*s++&127):EOL;
    }
}
