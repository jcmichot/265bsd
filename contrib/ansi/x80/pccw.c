/* Native lowering pass for 32- and 64-bit scalar operations.
 * Narrow operations retain the V7 tree. Wide objects become sequences of
 * words and the generated calls use the wide helpers in libc.a. */
#ifdef __PCC65__
#define FLATIR 1
#include "../pcc/tree.h"
#else
#include "../pcc65/tree.h"
#endif
#define LONG_T 3
#define REAL_T 4
#define ULONG_T 5
#define DOUBLE_T 6
#define WIDE(t) ((t)>=LONG_T&&(t)<=DOUBLE_T)
static u8 used,initList;
static u16 globals,variables,memberCount,objectCount;
static char token[1024],name[12];
static u8 tag;
/* Metadata and function signatures share the same paged arena of 16-byte slots.
 * Links are one-based indexes, never pointers into an evictable page. */
typedef struct {
    char name[12];
    u8 result,stack,count,types[15];
    u16 previous;
} Signature;
typedef struct {
    char name[12];
    u8 rec,type;
    u16 previous;
} Metadata;
static Signature currentValue;
#define current (&currentValue)
static u8 currentTypes[63];
#include "fastalloc.h"
#include "faralloc.h"
static char *records;
static u8 variableMask[32],nameHash;
static u16 recordsUsed,hotCount,widePage=65535u,wideHead;
static u8 dirty;
static Store65 wideStore;
#define WIDEBUF ((char*)PCC_WORK)
#define WIDEMAP ((u8*)(PCC_WORK+512u))
static void wideStart(void)
{
    u16 limit;
    fastinit();
    hotCount=((0xc000u-fastmark())/32)*2;
    records=fastalloc(hotCount*16);
    farinit(1);
    nextFrame=STORE->count<STORE->ram?STORE->count:STORE->ram;
    limit=(u16)(endFrame-nextFrame)+127;
    faropen(&wideStore,"/tmp/.pca.wsig",WIDEMAP,limit);
}
static void wideFlush(void)
{
    if(dirty){page65(&wideStore,2,widePage,WIDEBUF);dirty=0;}
}
static Signature *wideAt(u16 i)
{
    u16 page;
    if(i<hotCount)return (Signature*)(records+i*16);
    i-=hotCount;page=i>>5;
    if(widePage!=page){
        wideFlush();
        if(page<wideStore.pages)page65(&wideStore,1,page,WIDEBUF);
        else memset(WIDEBUF,0,512);
        widePage=page;
    }
    return (Signature*)(WIDEBUF+((i&31)<<4));
}
static void wideWrite(u16 i,void *value,u8 size)
{
    memcpy(wideAt(i),value,size);
    if(i>=hotCount)dirty=1;
}
static u16 metadataAdd(u16 previous,u8 rec,u8 type)
{
    Metadata m;
    strcpy(m.name,name);m.rec=rec;m.type=type;m.previous=previous;
    wideWrite(recordsUsed,&m,sizeof(m));
    if(!rec)variableMask[nameHash>>3]|=1<<(nameHash&7);
    return ++recordsUsed;
}
static Metadata *metadataFind(u16 head,u8 rec)
{
    Metadata *m;
    while(head){
        m=(Metadata*)wideAt(head-1);
        if(m->rec==rec&&!strcmp(name,m->name))return m;
        head=m->previous;
    }
    return 0;
}
static char *lexeme(id)
u8 id;
{
    u16 at=NODE(id).l+((u16)256)*NODE(id).r;
    u8 page=at>>9;
    if(tag!=page+1){
        sourceBlock(page,token);
        sourceBlock(page+1,token+512);
        tag=page+1;
    }
    return token+(at&511);
}
static void readName(u8 id)
{
    char *s=lexeme(id);
    u8 i=0;
    nameHash=0;
    while(*s=='_'||isalnum(*s)){
        if(i==11)error65("identifier");
        nameHash=nameHash*13+*s;name[i++]=*s++;
    }
    name[i]=0;
}
static u8 symbol(u8 id)
{
    Metadata *m;
    readName(id);
    if(!(variableMask[nameHash>>3]&(1<<(nameHash&7))))return 0;
    m=metadataFind(variables,0);
    return m?m->type:0;
}
static u8 make(op, l, r, e)
u8 op;
u8 l;
u8 r;
u8 e;
{
    Node *n;
    if(used==255)error65("wide tree full");
    n=&NODE(++used);
    n->op=op;n->l=l;n->r=r;n->extra=e;
    return used;
}
static u8 imm(n)
u16 n;
{return make(180,n,n>>8,0);}
static u8 call(fn, l, r)
u8 fn;
u8 l;
u8 r;
{return make(181,l,r,fn);}
/* Convert integer and fractional decimal digits separately. Extract the
 * leading 53 significant bits without using floating point on the host. */
/* Accumulate a literal as two target words. The compiler can compile
 * this pass even when 32-bit lowering is not yet available. */
static u16 lowWord,highWord;
static PROC pushDigit(base,d)
u8 base,d;
{
    u16 x=lowWord,y=highWord;
    lowWord=d;highWord=0;
    while(base--){
        u16 previous=highWord;
        lowWord+=x;
        highWord+=y;
        if(highWord<previous||(lowWord<x&&!++highWord))
            error65("integer range");
    }
}
static u8 numberNode(s)
char *s;
{
    u8 base=10,d;
    lowWord=highWord=0;
    if(*s=='0'){
        base=8;
        if(s[1]=='x'||s[1]=='X'){base=16;s+=2;}
    }
    while(*s){
        d=*s++;
        if(d>='0'&&d<='9')d-='0';
        else if(d>='A'&&d<='F')d-='A'-10;
        else if(d>='a'&&d<='f')d-='a'-10;
        else break;
        if(d>=base)error65("bad digit");
        pushDigit(base,d);
    }
    return call(3,imm(lowWord),imm(highWord));
}
static u8 decimal(s)
char *s;
{
    u8 digit[18],n=0,i,j,carry,point=255,bit,started=0;
    u16 exponent=1022;
    u16 a=0,b=0,c=0,d=0;
    lowWord=highWord=0;
    while(isdigit(*s)||*s=='.'){
        if(*s=='.'){point=n;s++;continue;}
        if(n==18)error65("decimal digits");
        digit[n++]=*s++-'0';
    }
    if(point==255)point=n;
    /* Shift the decimal point before binary conversion. */
    if(*s=='E'||*s=='e'){
        u8 negative=(*++s=='-'),power=0;
        if(*s=='+'||negative)s++;
        while(isdigit(*s)){
            power=10*power+(*s++-'0');
            if(power>18)error65("exponent range");
        }
        while(power--){
            if(negative){
                if(point)point--;
                else{
                    if(n==18)error65("decimal precision");
                    for(i=n;i;i--)digit[i]=digit[i-1];
                    digit[0]=0;n++;
                }
            }else{
                if(point==18)error65("decimal range");
                if(++point>n)digit[n++]=0;
            }
        }
    }
    for(i=0;i<point;i++){
        if(highWord>6553||(highWord==6553&&lowWord>39320))error65("decimal range");
        pushDigit(10,digit[i]);
    }
    if(highWord||lowWord){
        exponent=1054;
        while(!(highWord&32768)){
            highWord=(highWord<<1)|(lowWord>>15);
            lowWord<<=1;
            exponent--;
        }
        started=exponent-1022;
    }
    for(j=0;j<53;){
        if(started){
            bit=highWord>>15;
            highWord=(highWord<<1)|(lowWord>>15);
            lowWord<<=1;started--;
        }else{
            carry=0;
            for(i=n;i>point;i--){
                bit=digit[i-1]*2+carry;
                carry=bit>=10;
                digit[i-1]=carry?bit-10:bit;
            }
            bit=carry;
            if(!bit&&!j){
                if(--exponent<950){exponent=0;break;}
                continue;
            }
        }
        d=(d<<1)|(c>>15);
        c=(c<<1)|(b>>15);
        b=(b<<1)|(a>>15);
        a=(a<<1)|bit;
        j++;
    }
    d=(d&15)|(exponent<<4);
    return call(26,call(3,imm(a),imm(b)),call(3,imm(c),imm(d)));
}
static PROC declare(id, type)
u8 id;
u8 type;
{
    Node *n=&NODE(id);
    if(!id)return;
    if(n->op==79){
        u8 target=n->l;
        Node *var=&NODE(target);
        u8 copy=make(164,var->l,var->r,0);
        u8 set=make(149,copy,n->r,0);
        initList=make(12,initList,set,0);
        declare(target,type);
        memcpy(n,var,4);
        return;
    }
    if(n->op==74){declare(n->l,type);declare(n->r,type);return;}
    if(n->op!=164||symbol(id))error65("wide declaration");
    variables=metadataAdd(variables,0,type);
    n->l=make(164,n->l,n->r,0);n->r=imm(type==DOUBLE_T?4:2);n->op=59;n->extra=0;
}
static u8 promote(id, t, to)
u8 id;
u8 t;
u8 to;
{
    if(t==to)return id;
    if(to==DOUBLE_T){
        if(t==REAL_T)return call(35,id,0);
        if(!WIDE(t))id=call(t==7?5:4,id,0);
        return call(t==ULONG_T?37:28,id,0);
    }
    if(t==DOUBLE_T)return call(to==REAL_T?36:29,id,0);
    if(to==REAL_T&&(t==LONG_T||t==ULONG_T))return call(36,call(t==ULONG_T?37:28,id,0),0);
    if(t==REAL_T&&(to==LONG_T||to==ULONG_T))return call(29,call(35,id,0),0);
    if(to==REAL_T&&!WIDE(t))return call(t==7?22:21,id,0);
    if(t==REAL_T||to==REAL_T)error65("mixed float");
    if(WIDE(t))return id;
    return call(t==7?5:4,id,0);
}
/* A known function with a wide parameter receives all parameters on
 * the hardware stack. AX is reserved so the first wide value is contiguous
 * despite the return PC. Ordinary functions retain their original ABI. */
/* Up to 15 types inline; larger vectors immediately precede the
 * header, so no additional page pointer is needed. Types are reversed. */
static u8 vectorBlocks(u8 count)
{
    return count<=15?0:(count+31)>>5;
}
static void wideSave(Signature *value,u8 *types)
{
    u8 blocks=vectorBlocks(value->count),i;
    if(!value->stack&&!WIDE(value->result))return;
    if(recordsUsed&1)++recordsUsed;
    for(i=0;i<blocks;i++){
        u8 left=value->count-i*32;
        wideWrite(recordsUsed,types+i*32,left>32?32:left);recordsUsed+=2;
    }
    if(!blocks)memcpy(value->types,types,value->count);
    value->previous=wideHead;
    wideWrite(recordsUsed,value,sizeof(*value));
    wideHead=recordsUsed+1;recordsUsed+=2;
}
static u16 wideFind(void)
{
    u16 i=wideHead;
    Signature *s;
    while(i){
        s=wideAt(i-1);
        if(!strcmp(name,s->name))return i;
        i=s->previous;
    }
    return 0;
}
static void wideTypes(u16 i,Signature *s,u8 *types)
{
    u8 blocks=vectorBlocks(s->count),j;
    if(!blocks){memcpy(types,s->types,s->count);return;}
    for(j=0;j<blocks;j++){
        u8 left=s->count-j*32;
        memcpy(types+j*32,wideAt(i-1-2*blocks+2*j),left>32?32:left);
    }
}
static u8 lower();
static PROC parameters(id, type)
u8 id;
u8 type;
{
    Node *n=&NODE(id);
    if(!id)return;
    while(n->op==10||n->op==50){
        parameters(n->r,type);id=n->l;n=&NODE(id);
    }
    if(n->op==17){
        if(WIDE(n->extra)){
            parameters(n->l,n->extra);
            n->extra=6; /* Fetch the slot's address as for a word array. */
            current->stack=1;
        }
        return;
    }
    if(n->op!=164)error65("parameter");
    symbol(id);
    variables=metadataAdd(variables,0,type);
}
static PROC slots(id)
u8 id;
{
    u8 type;
    Node *n=&NODE(id);
    if(!id)return;
    while(n->op==71){slots(n->r);id=n->l;n=&NODE(id);}
    if(current->count==63)error65("ABI parameter slots");
    type=symbol(id);
    currentTypes[current->count++]=type;
    /* Separate assignments avoid a cc65 nested-conditional miscompile. */
    n->extra=1;
    if(type==DOUBLE_T)n->extra=4;
    else if(type)n->extra=2;
}
/* Actual lists are left-associated; walk right-to-left, as the
 * signature vector is stored in reverse order. Rewrite existing list
 * records instead of allocating a second tree of argument nodes. */
static u8 actuals(u8 id,u8 *types,u8 *index)
{
    u8 root=id,parent=0,leaf,t,want,width,count=*index;
    Node *n;
    for(;;){
        n=&NODE(id);
        leaf=n->op==125?n->r:id;
        if(!*index)error65("too many arguments");
        want=types[count-*index];--*index;
        t=lower(leaf);
        if(want)leaf=promote(leaf,t,want);
        else if(t==DOUBLE_T)leaf=call(29,leaf,0);
        else if(t==REAL_T)leaf=call(6,leaf,0);
        width=1;
        if(want==DOUBLE_T)width=4;
        else if(want)width=2;
        if(n->op==125){
            n->r=leaf;n->extra=width;parent=id;id=n->l;
        }else{
            id=make(125,imm(0),leaf,width);
            if(parent)NODE(parent).l=id;else root=id;
            return root;
        }
    }
}
static u8 invoke(n)
Node *n;
{
    Signature saved;
    u16 i;
    u8 index,types[63];
    readName(n->l);
    /* The native libc returns long in A, X, $32 and $33. */
    if(!strcmp(name,"atol")||!strcmp(name,"time")){lower(n->r);return LONG_T;}
    i=wideFind();
    if(i){
        /* Nested calls can evict a signature page. Keep a private copy. */
        memcpy(&saved,wideAt(i-1),sizeof(saved));
        if(saved.stack){
            if(!n->r)error65("missing arguments");
            wideTypes(i,&saved,types);index=saved.count;
            n->r=actuals(n->r,types,&index);
            if(index)error65("argument count");
        }else lower(n->r);
        return saved.result;
    }
    lower(n->r);
    return 0;
}
static PROC protoParams(u8 id, Signature *sig)
{
    Node *n=&NODE(id);
    u8 t;
    if(!id)return;
    while(n->op==10){protoParams(n->r,sig);id=n->l;n=&NODE(id);}
    if(n->op!=17||sig->count==63)error65("prototype parameters");
    t=n->extra;
    if(n->l&&NODE(n->l).op==56)t=0;
    if(WIDE(t))sig->stack=1;else t=0;
    currentTypes[sig->count++]=t;
}
static PROC prototype(Node *n)
{
    Signature sample;
    readName(n->l);
    memset(&sample,0,sizeof(sample));
    strcpy(sample.name,name);sample.result=n->extra;
    protoParams(n->r,&sample);wideSave(&sample,currentTypes);
}
static PROC function(n)
Node *n;
{
    Node *decl=&NODE(n->l);
    variables=globals;
    readName(decl->l);
    memset(current,0,sizeof(*current));
    strcpy(current->name,name);
    current->result=n->extra;
    parameters(NODE(n->r).l,0);
    if(current->stack){
        slots(decl->r);
        decl->extra=1;
    }
    wideSave(current,currentTypes);
    lower(NODE(n->r).r);
    if(!NODE(0).r)variables=globals;
}
/* Keep the original member type until every expression is lowered.
 * The back end sees arrays of words, preserving byte offsets in unions. */
static PROC fieldNames(id, rec, t)
u8 id;
u8 rec;
u8 t;
{
    Node *n=&NODE(id);
    if(n->op==50){fieldNames(n->l,rec,t);fieldNames(n->r,rec,t);return;}
    if(n->op!=164)error65("wide field");
    readName(id);
    memberCount=metadataAdd(memberCount,rec,t);
    n->l=make(164,n->l,n->r,0);n->r=imm(t==DOUBLE_T?4:2);n->op=59;n->extra=0;
}
static PROC fields(id, rec)
u8 id;
u8 rec;
{
    Node *n=&NODE(id);
    if(n->op==45){fields(n->l,rec);fields(n->r,rec);}
    else if(n->op==46&&WIDE(n->extra)){
        fieldNames(n->l,rec,n->extra);n->extra=2;
    }
}
static PROC objectsOf(id, rec)
u8 id;
u8 rec;
{
    Node *n=&NODE(id);
    if(n->op==74){objectsOf(n->l,rec);objectsOf(n->r,rec);return;}
    if(n->op!=164)return;
    readName(id);objectCount=metadataAdd(objectCount,rec,0);
}
static u8 scalar(id)
u8 id;
{
    u8 rec;
    Metadata *m;
    Node *n=&NODE(id);
    if(n->op==164)return symbol(id);
    if(n->op!=163||NODE(n->l).op!=164)return 0;
    readName(n->l);
    /* Objects have a record id rather than a scalar type. */
    {
        u16 head=objectCount;
        while(head){
            m=(Metadata*)wideAt(head-1);
            if(!strcmp(name,m->name)){
                rec=m->rec;readName(n->r);
                m=metadataFind(memberCount,rec);
                return m?m->type:0;
            }
            head=m->previous;
        }
    }
    return 0;
}
static u8 conditionResult(u8 id,u8 t)
{
    if(!WIDE(t))return id;
    return call(t==DOUBLE_T?34:t==REAL_T?23:15,id,promote(imm(0),0,t));
}
static u8 condition(u8 id)
{
    return conditionResult(id,lower(id));
}
/* Keep expressions in a separate pageable function. */
/* Arithmetic lowering has no recursion proportional to binary depth.
 * The six operator codes map to six left markers and 48 right
 * markers (one for each possible type of the completed left child).
 * The operator's extra byte (division/comparison variant) stays intact. */
static const u8 arithmeticOps[]={129,130,132,128,126,133};
static u8 binaryResult(u8 id,u8 a,u8 b)
{
    Node *n=&NODE(id);
    u8 l=n->l,r=n->r,op=n->op,t,fn;
        if(!WIDE(a)&&!WIDE(b))return 0;
        t=a==DOUBLE_T||b==DOUBLE_T?DOUBLE_T:
          a==REAL_T||b==REAL_T?REAL_T:
          a==ULONG_T||b==ULONG_T?ULONG_T:LONG_T;
        l=promote(l,a,t);r=promote(r,b,t);
        if(op==126||op==133){
            if(t==REAL_T||t==DOUBLE_T){
                n->l=call(t==DOUBLE_T?34:23,l,r);n->r=imm(0);return 0;
            }
            n->l=call(t==ULONG_T?16:15,l,r);n->r=imm(0);return 0;
        }
        if(op==129)fn=8;
        else if(op==130)fn=9;
        else if(op==132)fn=10;
        else fn=(n->extra=='/'?11:12)+(t==ULONG_T?2:0);
        if(t==REAL_T||t==DOUBLE_T){
            if(fn==12)error65("float modulo");
            fn+=t==DOUBLE_T?22:9;
        }
        memcpy(n,&NODE(call(fn,l,r)),4);return t;
}
static u8 unaryResult(u8 id,u8 completed)
{
    Node *n=&NODE(id);
    u8 l=n->l,r=n->r,t,a=completed,b=completed;
    switch(n->op){
    case 158:
        t=n->extra;
        if(WIDE(t))memcpy(n,&NODE(promote(l,a,t)),4);
        else if(a==REAL_T||a==DOUBLE_T)memcpy(n,&NODE(call(a==DOUBLE_T?29:6,l,0)),4);
        return t;
    case 149:
        t=scalar(l);
        if(t)memcpy(n,&NODE(call(t==DOUBLE_T?25:2,promote(r,b,t),l)),4);
        else if(b==DOUBLE_T)n->r=call(29,r,0);
        else if(b==REAL_T)n->r=call(6,r,0);
        return t;
    case 154:
        t=completed;

        if(WIDE(t))memcpy(n,&NODE(call(t==DOUBLE_T?27:t==REAL_T?7:0,l,0)),4);
        return t;
    case 155:
        n->l=conditionResult(l,completed);return 0;
    }
    return 0;
}
static u8 ternaryResult(u8 id,u8 a,u8 b)
{
    Node *n=&NODE(id);
    u8 t=a==DOUBLE_T||b==DOUBLE_T?DOUBLE_T:
      a==REAL_T||b==REAL_T?REAL_T:
      a==ULONG_T||b==ULONG_T?ULONG_T:WIDE(a)?a:b;
    if(WIDE(t)){n->r=promote(n->r,a,t);n->extra=promote(n->extra,b,t);}
    return t;
}
static u8 lowerArithmetic(u8 id)
{
    u8 parent=0,next,op,i,t,a;
down:
    op=NODE(id).op;
    for(i=0;i<6&&arithmeticOps[i]!=op;i++);
    if(i<6){
        next=NODE(id).l;NODE(id).l=parent;NODE(id).op=190+i;
        parent=id;id=next;goto down;
    }
    if(op==154||op==158||(op==155&&NODE(id).extra=='!')||
       op==137||op==138||op==147){
        next=NODE(id).l;NODE(id).l=parent;
        /* Assign before computing NODE(): cc65 can miscompile chained
         * conditional expressions whose destination is an indexed lvalue. */
        if(op==154)op=244;
        else if(op==158)op=245;
        else if(op==155)op=247;
        else if(op==137)op=248;
        else if(op==138)op=249;
        else op=188;
        NODE(id).op=op;
        parent=id;id=next;goto down;
    }
    if(op==149){
        next=NODE(id).r;NODE(id).r=parent;NODE(id).op=246;
        parent=id;id=next;goto down;
    }
    t=lower(id);
up:
    if(!parent)return t;
    op=NODE(parent).op;
    if(op>=180&&op<=187){
        next=NODE(parent).extra;NODE(parent).extra=id;NODE(parent).op=147;
        t=ternaryResult(parent,op-180,t);
    }else if(op==188||op==248||op==249){
        next=NODE(parent).l;NODE(parent).l=conditionResult(id,t);
        id=NODE(parent).r;NODE(parent).r=next;
        if(op==188)op=189;else op+=2;
        NODE(parent).op=op;goto down;
    }else if(op==189){
        next=NODE(parent).r;NODE(parent).r=id;
        id=NODE(parent).extra;NODE(parent).extra=next;
        NODE(parent).op=180+(t&7);goto down;
    }else if(op==250||op==251){
        next=NODE(parent).r;NODE(parent).r=conditionResult(id,t);
        if(op==250)op=137;else op=138;
        NODE(parent).op=op;t=0;
    }else if(op>=244&&op<=247){
        if(op==246){
            next=NODE(parent).r;NODE(parent).r=id;NODE(parent).op=149;
        }else{
            next=NODE(parent).l;NODE(parent).l=id;
            if(op==244)op=154;else if(op==245)op=158;else op=155;
            NODE(parent).op=op;
        }
        t=unaryResult(parent,t);
    }else if(op<196){
        next=NODE(parent).l;NODE(parent).l=id;
        id=NODE(parent).r;NODE(parent).r=next;
        NODE(parent).op=196+(op-190)*8+(t&7);goto down;
    }else{
        op-=196;a=op&7;
        next=NODE(parent).r;NODE(parent).r=id;
        NODE(parent).op=arithmeticOps[op>>3];
        t=binaryResult(parent,a,t);
    }
    id=parent;parent=next;goto up;
}
static u8 lowerExpr(id)
u8 id;
{
    Node *n=&NODE(id);
    u8 l=n->l,r=n->r,op=n->op,t;
    switch(op){
    case 151:case 156:
        if(NODE(l).op==164&&symbol(l))error65("use += 1");
        return 0;
    case 163:case 164:
        t=scalar(id);
        if(t)memcpy(n,&NODE(call(t==DOUBLE_T?24:1,make(op,l,r,n->extra),0)),4);
        return t;
    case 165:
        t=n->extra;
        if(!t||t==7)return t;
        if(t==DOUBLE_T||t==REAL_T){
            u8 value=decimal(lexeme(id));
            if(t==REAL_T)value=call(36,value,0);
            memcpy(n,&NODE(value),4);return t;
        }
        {
            u8 value=numberNode(lexeme(id));
            /* C89 chooses unsigned long if a long literal does not
             * fit signed long (including unsuffixed hex/octal). */
            if(highWord&32768u)t=ULONG_T;
            memcpy(n,&NODE(value),4);return t;
        }
    case 159:
        if(WIDE(n->extra))memcpy(n,&NODE(imm(n->extra==DOUBLE_T?8:4)),4);
        return 0;
    case 157:
        t=NODE(l).op==165?NODE(l).extra:
          NODE(l).op==164?symbol(l):0;
        if(WIDE(t))memcpy(n,&NODE(imm(t==DOUBLE_T?8:4)),4);
        return 0;
    case 158:return lowerArithmetic(id);
    case 139:case 140:case 141:case 142:
        if(scalar(l)){
            u8 load=make(NODE(l).op,NODE(l).l,NODE(l).r,NODE(l).extra);
            n->op=149;
            n->r=make(op==139?132:op==140?128:op==141?129:130,load,r,n->extra);
            return lower(id);
        }
        return 0;
    case 149:case 154:
        return lowerArithmetic(id);
    case 129:case 130:case 132:case 128:case 126:case 133:
        return lowerArithmetic(id);
    default:
        if((op==151||op==156||(op>=139&&op<=146))&&NODE(l).op==164&&symbol(l))
            error65("wide update");
        return 0;
    }
}
/* The left-associated list spine is threaded through its left links.
 * Restore each link before lowering its right child, preserving order. */
static void lowerList(u8 id)
{
    u8 parent=0,next;
    for(;;){
        u8 op=NODE(id).op;
        if(!id||(op!=1&&op!=12&&op!=9&&op!=10&&op!=118&&
                 op!=125&&op!=127&&op!=116))break;
        next=NODE(id).l;NODE(id).l=parent;parent=id;id=next;
    }
    lower(id);
    while(parent){
        next=NODE(parent).l;NODE(parent).l=id;
        lower(NODE(parent).r);id=parent;parent=next;
    }
}
static u8 lower(id)
u8 id;
{
    Node *n=&NODE(id);
    u8 l,r,op,t,a;
    u16 savedVars,savedObjects;

    while(id&&NODE(id).op==92&&!NODE(id).l)id=NODE(id).r;
    if(!id)return 0;
    n=&NODE(id);op=n->op;l=n->l;r=n->r;
    switch(op){
    case 1:case 12:case 9:case 10:case 118:
    case 125:case 127:case 116:lowerList(id);return 0;
    case 96:case 97:case 98:case 99:
        n->l=condition(l);lower(r);if(op==97)lower(n->extra);return 0;
    case 137:case 138:case 147:return lowerArithmetic(id);
    case 155:if(n->extra=='!')return lowerArithmetic(id);return 0;
    case 100:lower(l);lower(r);lower(n->extra);return 0;
    case 188:prototype(n);return 0;
    case 8:function(n);return 0;
    case 184:
        lower(l);
        if(r)variables=globals;
        return 0;
    case 92:
        savedObjects=objectCount;savedVars=variables;initList=0;lower(l);
        if(initList)n->r=make(12,initList,r,0);
        initList=0;
        lower(n->r);
        if(!NODE(0).r||id!=NODE(1).r){variables=savedVars;objectCount=savedObjects;}
        return 0;
    case 6:case 15:
        if(op==15)lower(l);
        if(n->extra>7)objectsOf(op==15?r:l,n->extra);
        if(WIDE(n->extra)){
            declare(op==15?r:l,n->extra);
            if(op==6&&initList)error65("wide global initializer");n->extra=2;
            if(op==6)globals=variables;
        }else if(op==15)lower(r);
        return 0;
    case 17:if(WIDE(n->extra))error65("wide argument");return 0;
    case 161:case 162:return invoke(n);
    case 79:lower(r);return 0;
    case 105:
        a=lower(l);
        t=current->result;
        if(WIDE(t))n->l=promote(l,a,t);
        else if(a==DOUBLE_T||a==REAL_T)n->l=call(a==DOUBLE_T?29:6,l,0);
        return 0;
    default:return lowerExpr(id);
    }
}
static PROC unit(root)
u8 root;
{
    u8 i;
    if(NODE(root).op!=184)memberCount=objectCount=0;
    used=NODE(0).l;
    for(i=7;i<=NODE(0).l&&i;i++)
        if(NODE(i).op==40)fields(NODE(i).r,i);
    lower(root);
}
static PROC rewrite(page)
u8 page;
{
    u8 i;
    for(i=0;i<2;i++,page++){
        char *buf=(char*)IR+((u16)512)*i;
        if(page<STORE->ram)os->aux(2,PHYSICAL(page),ADDRESS(page),buf);
        else if(vol->write(STORE->ino,(page-STORE->ram)*((u16)512),buf,512)!=512)
            error65("tree write");
    }
}
int program(argc, argv)
int argc;
char **argv;
{
    u8 page;
    if(argc!=3||IRMAGIC!=153)return 1;
    if(setjmp(errors)){
        close65(&wideStore);
        freePages();return 1;
    }
    wideStart();
    if(STORE->count==STORE->treeStart){
        unit(IRROOT);
    }else for(page=STORE->treeStart;page<STORE->count;page+=2){
        sourceBlock(page,(char*)IR);sourceBlock(page+1,(char*)IR+512);
        unit(NODE(0).op);rewrite(page);
    }
    close65(&wideStore);
    os->arguments[1]=' ';os->command="/lib/pca2";os->monitor->m->refresh=7;
    return 0;
}
