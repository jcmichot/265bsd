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
static u8 used,globals,variables,initList;
/* Flat spelling tables keep the bootstrap within eight record types. */
#ifdef __PCC65__
#define names ((char*)0xb000)
#define token ((char*)0xbc00)
#else
static char names[416],token[1024];
#endif
#define spelling(i) (names+13*(i))
#define typeAt(i) names[13*(i)+12]
static char name[12];
static u8 tag;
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
static u8 symbol(id)
u8 id;
{
    char *s=lexeme(id);
    u8 i=0;
    while(*s=='_'||isalnum(*s)){
        if(i==11)error65("identifier");
        name[i++]=*s++;
    }
    name[i]=0;
    for(i=variables;i;i--)if(!strcmp(name,spelling(i-1)))return typeAt(i-1);
    return 0;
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
        lowWord+=x;
        highWord+=y+(lowWord<x);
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
    if(n->op!=164||variables>=32||symbol(id))error65("wide declaration");
    strcpy(spelling(variables),name);
    typeAt(variables++)=type;
    memcpy(n,&NODE(make(59,make(164,n->l,n->r,0),imm(type==DOUBLE_T?4:2),0)),4);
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
typedef struct {
    char name[12];
    u8 result,stack,count,types[12];
} Signature;
static Signature *current;
#ifdef __PCC65__
#define signatures ((Signature*)0xb200)
#else
static Signature signatures[32];
#endif
static u8 functions;
static u8 lower();
static PROC parameters(id, type)
u8 id;
u8 type;
{
    Node *n=&NODE(id);
    if(!id)return;
    if(n->op==10||n->op==50){
        parameters(n->l,type);parameters(n->r,type);return;
    }
    if(n->op==17){
        if(WIDE(n->extra)){
            parameters(n->l,n->extra);
            n->extra=6; /* Fetch the slot's address as for a word array. */
            current->stack=1;
        }
        return;
    }
    if(n->op!=164||variables>=32)error65("parameter");
    symbol(id);
    strcpy(spelling(variables),name);
    typeAt(variables++)=type;
}
static PROC slots(id)
u8 id;
{
    u8 type;
    Node *n=&NODE(id);
    if(!id)return;
    if(n->op==71){slots(n->l);slots(n->r);return;}
    if(current->count==12)error65("parameter count");
    type=symbol(id);
    current->types[current->count++]=type;
    n->extra=type==DOUBLE_T?4:type?2:1;
}
static u8 actuals(id, sig, index)
u8 id;
Signature *sig;
u8 *index;
{
    u8 list=0,t,want;
    if(NODE(id).op==125){
        list=actuals(NODE(id).l,sig,index);
        id=NODE(id).r;
    }else list=imm(0);
    if(*index>=sig->count)error65("too many arguments");
    want=sig->types[(*index)++];
    t=lower(id);
    if(want)id=promote(id,t,want);
    else if(t==DOUBLE_T)id=call(29,id,0);
    else if(t==REAL_T)id=call(6,id,0);
    return make(125,list,id,want==DOUBLE_T?4:want?2:1);
}
static u8 invoke(n)
Node *n;
{
    Signature *sig;
    u8 i,index=0;
    symbol(n->l);
    /* The native libc returns long in A, X, $32 and $33. */
    if(!strcmp(name,"atol")||!strcmp(name,"time")){lower(n->r);return LONG_T;}
    for(i=0;i<functions;i++){
        sig=signatures+i;
        if(strcmp(name,sig->name))continue;
        if(sig->stack){
            if(!n->r)error65("missing arguments");
            n->r=actuals(n->r,sig,&index);
            if(index!=sig->count)error65("argument count");
        }else lower(n->r);
        return sig->result;
    }
    lower(n->r);
    return 0;
}
static PROC function(n)
Node *n;
{
    Node *decl=&NODE(n->l);
    if(functions==32)error65("function signatures");
    current=signatures+functions++;
    variables=globals;
    symbol(decl->l);
    strcpy(current->name,name);
    current->result=n->extra;
    parameters(NODE(n->r).l,0);
    if(current->stack){
        slots(decl->r);
        decl->extra=1;
    }
    lower(NODE(n->r).r);
    if(!NODE(0).r)variables=globals;
}
/* Keep the original member type until every expression is lowered.
 * The back end sees arrays of words, preserving byte offsets in unions. */
#ifdef __PCC65__
#define members ((char*)0xb600)
#define objects ((char*)0xb800)
#else
static char members[448],objects[448];
#endif
#define fieldName(p,i) ((p)+14*(i))
#define recordAt(p,i) (p)[14*(i)+12]
#define fieldType(i) members[14*(i)+13]
static u8 memberCount,objectCount;
static PROC fieldNames(id, rec, t)
u8 id;
u8 rec;
u8 t;
{
    Node *n=&NODE(id);
    if(n->op==50){fieldNames(n->l,rec,t);fieldNames(n->r,rec,t);return;}
    if(n->op!=164||memberCount>=32)error65("wide field");
    symbol(id);
    strcpy(fieldName(members,memberCount),name);
    recordAt(members,memberCount)=rec;
    fieldType(memberCount++)=t;
    memcpy(n,&NODE(make(59,make(164,n->l,n->r,0),imm(t==DOUBLE_T?4:2),0)),4);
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
    if(objectCount==32)error65("record objects");
    symbol(id);strcpy(fieldName(objects,objectCount),name);
    recordAt(objects,objectCount++)=rec;
}
static u8 scalar(id)
u8 id;
{
    u8 i,j;
    Node *n=&NODE(id);
    if(n->op==164)return symbol(id);
    if(n->op!=163||NODE(n->l).op!=164)return 0;
    symbol(n->l);
    for(i=objectCount;i;i--)if(!strcmp(name,fieldName(objects,i-1))){
        symbol(n->r);
        for(j=0;j<memberCount;j++)
            if(recordAt(objects,i-1)==recordAt(members,j)&&!strcmp(name,fieldName(members,j)))
                return fieldType(j);
        break;
    }
    return 0;
}
static u8 condition(id)
u8 id;
{
    u8 t=lower(id);
    if(!WIDE(t))return id;
    return call(t==DOUBLE_T?34:t==REAL_T?23:15,id,promote(imm(0),0,t));
}
/* Keep expressions in a separate pageable function. */
static u8 lowerExpr(id)
u8 id;
{
    Node *n=&NODE(id);
    u8 l=n->l,r=n->r,op=n->op,t,a,b,fn;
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
        if(!t)return 0;
        if(t==DOUBLE_T){memcpy(n,&NODE(decimal(lexeme(id))),4);return t;}
        memcpy(n,&NODE(numberNode(lexeme(id))),4);return t;
    case 159:
        if(WIDE(n->extra))memcpy(n,&NODE(imm(n->extra==DOUBLE_T?8:4)),4);
        return 0;
    case 157:
        if(NODE(l).op==164&&(t=symbol(l))!=0)memcpy(n,&NODE(imm(t==DOUBLE_T?8:4)),4);
        return 0;
    case 158:
        a=lower(l);t=n->extra;
        if(WIDE(t))memcpy(n,&NODE(promote(l,a,t)),4);
        else if(a==REAL_T||a==DOUBLE_T)memcpy(n,&NODE(call(a==DOUBLE_T?29:6,l,0)),4);
        return t;
    case 139:case 140:case 141:case 142:
        if(scalar(l)){
            u8 load=make(NODE(l).op,NODE(l).l,NODE(l).r,NODE(l).extra);
            n->op=149;
            n->r=make(op==139?132:op==140?128:op==141?129:130,load,r,n->extra);
            return lower(id);
        }
        return 0;
    case 149:
        t=scalar(l);
        b=lower(r);
        if(t)memcpy(n,&NODE(call(t==DOUBLE_T?25:2,promote(r,b,t),l)),4);
        else if(b==DOUBLE_T)n->r=call(29,r,0);
        else if(b==REAL_T)n->r=call(6,r,0);
        return t;
    case 154:
        t=lower(l);
        if(WIDE(t))memcpy(n,&NODE(call(t==DOUBLE_T?27:t==REAL_T?7:0,l,0)),4);
        return t;
    case 129:case 130:case 132:case 128:case 126:case 133:
        a=lower(l);b=lower(r);
        if(!WIDE(a)&&!WIDE(b))return 0;
        t=WIDE(a)?a:b;
        if(b==ULONG_T||b==REAL_T)t=b;
        if(a==DOUBLE_T||b==DOUBLE_T)t=DOUBLE_T;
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
    default:
        if((op==151||op==156||(op>=139&&op<=146))&&NODE(l).op==164&&symbol(l))
            error65("wide update");
        return 0;
    }
}
static u8 lower(id)
u8 id;
{
    Node *n=&NODE(id);
    u8 l,r,op,t,a,b;

    if(!id)return 0;
    op=n->op;l=n->l;r=n->r;
    switch(op){
    case 1:case 12:case 9:case 10:case 118:
    case 125:case 127:case 116:lower(l);lower(r);return 0;
    case 96:case 97:case 98:case 99:
        n->l=condition(l);lower(r);if(op==97)lower(n->extra);return 0;
    case 137:case 138:n->l=condition(l);n->r=condition(r);return 0;
    case 155:if(n->extra=='!')n->l=condition(l);return 0;
    case 100:lower(l);lower(r);lower(n->extra);return 0;
    case 147:
        n->l=condition(l);a=lower(r);b=lower(n->extra);
        t=a==DOUBLE_T||b==DOUBLE_T?DOUBLE_T:WIDE(a)?a:b;
        if(WIDE(t)){n->r=promote(r,a,t);n->extra=promote(n->extra,b,t);}
        return t;
    case 8:function(n);return 0;
    case 184:
        lower(l);
        if(r)variables=globals;
        return 0;
    case 92:
        b=objectCount;a=variables;initList=0;lower(l);
        if(initList)n->r=make(12,initList,r,0);
        initList=0;
        lower(n->r);
        if(!NODE(0).r||id!=NODE(1).r){variables=a;objectCount=b;}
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
    memset(signatures,0,864);
    if(setjmp(errors)){freePages();return 1;}
    if(STORE->count==STORE->treeStart){
        unit(IRROOT);
    }else for(page=STORE->treeStart;page<STORE->count;page+=2){
        sourceBlock(page,(char*)IR);sourceBlock(page+1,(char*)IR+512);
        unit(NODE(0).op);rewrite(page);
    }
    os->arguments[1]=' ';os->command="/bin/pcc2";os->monitor->m->refresh=7;
    return 0;
}
