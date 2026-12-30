/* LR engine for V7 mip/cgram.y. Large byacc tables are paged from V7.
 * The semantic actions below implement only the supported K&R productions. */
#define PASS_ONE
#ifdef __PCC65__
#define FLATIR 1
#endif
#include "tree.h"
#include "grammar.h"
static u16 used;
#ifdef BIGTREE
#include "large.h"
typedef u16 Index;
#undef NODE
#define NODE(id) (*largeAt(id))
#define STACKMAX 72
#else
typedef u8 Index;
#define STACKMAX 96
#endif
#ifdef HOST
static u16 states[96];
static u8 vals[96];
#else
/* The two grammar cache pages end at $0dff. */
#define states ((u16*)0xe00)
#define vals ((Index*)(0xe00+2*STACKMAX))
#endif
static char *cursor;
static u8 wide,extraPass;
#ifndef HOST
#define src ((char*)0xbc00)
static u16 pageBase;
/* One page of lookahead keeps tokens contiguous across page boundaries. */
static PROC slide()
{
    if(cursor>=src+512){
        cursor-=512;pageBase+=512;
        memcpy(src,src+512,512);
        sourceBlock((pageBase>>9)+1,src+512);
    }
}
#else
#define slide()
#define pageBase 0
#endif
#ifdef FASTLR
/* All decisions are resident. Six token bits plus one result bit fit
 * in each key. The last byte names a shorter row, or zero to stop. */
#define tableSlot(s) ((int*)0xa00+((u16)(s)<<8))
static int action(u16 index,u8 token)
{
    u8 key;
    if(!index||token>=64)return -1;
    if(index&0x8000){
        key=((index>>8)&127);
        if(lrMask[(u16)key*8+(token>>3)]&(1<<(token&7)))return (u8)index;
        return -1;
    }
    while(index){
        key=lrData[index];
        if(key>=128)index=lrShift[key-128];
        else if((key&63)==token)return lrData[index+1]+((key&64)?256:0);
        else index+=2;
    }
    return -1;
}
static int transition(u8 nt,u16 state)
{
    u8 i=lrStart[nt];
    if(i)for(;;){
        if((lrKeys[i]&32767)==state)return lrValues[i];
        if(lrKeys[i]&32768u)break;
        i++;
    }
    return yydgoto[nt];
}
#else
#ifdef HOST
PccTree tree;
static short big[4864];
#define table(i) big[i]
#else
static u16 ino;
#define tableSlot(s) ((int*)0xa00+((u16)(s)<<8))
static u8 pccTags[4];
static u16 tablePages;
static int table(index)
u16 index;
{
    u8 page=index>>8,slot=index>=1979;
    /* The three new pages use a separate bank to avoid the source
     * spool at $4000. Small configurations read through V7. */
    u8 bank=page<16?2:3;
    u8 low=page&15;
    u16 size=512;
    if(pccTags[slot]!=page+1){
        if(page<16?(tablePages&(((u16)1)<<low)):(pccTags[2]&(1<<low))){
            os->aux(1,os->monitor->bankmap[bank],0x20+2*low,tableSlot(slot));
        }else{
            if(vol->read(ino,(u16)page*512,tableSlot(slot),size)!=size)error65("pcc.tbl");
            if(*os->banks>bank){
                os->aux(2,os->monitor->bankmap[bank],0x20+2*low,tableSlot(slot));
                if(page<16)tablePages|=((u16)1)<<low;
                else pccTags[2]|=1<<low;
            }
        }
        pccTags[slot]=page+1;
    }
    return tableSlot(slot)[index&255];
}
#endif
static int action(base, token)
int base;
int token;
{
    int i=base+token;
    if(!base||i<0||i>1978||table(1979+i)!=token)return -1;
    return table(i);
}
#endif
static Index node(op, left, right, extra)
u8 op;
Index left;
Index right;
Index extra;
{
#ifdef BIGTREE
    Large *n;
    if(!(++used&63))savePage((char*)TAIL,512);
    n=TAIL+(used&63);
    n->op=op;n->l=left;n->r=right;n->extra=extra;
#else
    Node *n;
    if(++used>255){
#ifdef HOST
        error65("tree full");
#else
        longjmp(errors,2);
#endif
    }
    n=&NODE(used);n->op=op;n->l=left;n->r=right;n->extra=extra;
#endif
    return used;
}
/* File-scope aliases are registered at the declaration reduction. */
#ifdef HOST
static char aliases[16][12];
#define aliasAt(i) aliases[i]
#else
#define aliasAt(i) ((char*)0xf20+12*(i))
#endif
#ifdef HOST
static char candidate[12];
#else
#define candidate ((char*)0x7502)
#endif
static Index aliasType[16];
static u8 aliasCount,declaring,fileAliases;
/* A function returning a pointer cannot use the implicit int result.
 * Retain its name and base type across the compact function windows.
 * Read the spelling through the grammar buffers, without moving cursor. */
#ifdef HOST
#define RETURNS
#endif
#ifdef BIGTREE
#define RETURNS
#endif
static Index pointerFn;
static u8 localStatic;
static u16 enumNext,enumValue[16];
#ifdef RETURNS
static char fnName[144];
static Index fnBase[12];
static u8 fnCount;
#endif
static PROC spelling(id, out)
Index id;
char *out;
{
    u16 off=NODE(id).l+256*NODE(id).r;
    char *p;
#ifdef HOST
    p=src+off;
#else
#ifdef FASTLR
    if(off>=pageBase&&off-pageBase<1012)p=src+(off-pageBase);
    else{
#endif
    p=(char*)tableSlot(0);
#ifndef FASTLR
    pccTags[0]=pccTags[1]=0;
#endif
    sourceBlock(off>>9,p);
    if((off&511)>500)sourceBlock((off>>9)+1,p+512);
    p+=off&511;
#ifdef FASTLR
    }
#endif
#endif
    while(isalnum(*p)||*p=='_')*out++=*p++;
    *out=0;
}
#ifdef RETURNS
static Index invocation(op, target, args)
u8 op;
Index target;
Index args;
{
    Index id=node(op,target,args,0),base;
    char name[12];
    u8 i;
    if(fnCount&&NODE(target).op==164){
        spelling(target,name);
        for(i=0;i<fnCount;i++)if(!strcmp(fnName+12*i,name)){
            base=fnBase[i];
            if(base>7)base=node(56,0,0,base);
            else base=base==1?3:4;
            return node(158,id,0,base);
        }
    }
    return id;
}
#else
#define invocation(op,target,args) node(op,target,args,0)
#endif
#ifdef __PCC65__
/* Keep each dispatch table and its cases inside one 12 KiB module. */
static Index reduceRest();
#endif
static Index reduce65(r, v)
u8 r;
Index *v;
{
    switch(r){
    case 1:case 12:return v[0]?node(r,v[0],v[1],0):v[1];
    case 5:localStatic=0;fileAliases=aliasCount;return v[0]==2?0:node(5,v[0],0,0);
    case 7:localStatic=0;return 0;
    case 14:localStatic=0;return v[0];
    /* V7 cgram.y enum productions. A zero alias type marks an integer
     * constant. Store its value independently of the current IR window. */
    case 31:case 32:case 33:return 2;
    case 34:case 35:enumNext=0;return 0;
    case 36:case 37:return 0;
    case 38:case 39:
        if(aliasCount==16)error65("aliases");
        if(r==39){
            Index value=v[2];
            if(NODE(value).op==180)enumNext=NODE(value).l+256*NODE(value).r;
            else{
                if(NODE(value).op!=165)error65("enum value");
                spelling(value,candidate);
                enumNext=wordValue(candidate);
            }
        }
        spelling(v[0],aliasAt(aliasCount));
        aliasType[aliasCount]=0;
        enumValue[aliasCount++]=enumNext++;
        return 0;
    case 30:case 44:return v[0];
    case 42:return node(42,0,0,v[0]);
    case 40:return node(r,v[0],v[2],NODE(v[0]).extra);
    case 41:return node(r,v[1],0,0);
    case 43:
#ifdef BIGTREE
        setExtra(v[1],v[0]);
#else
        NODE(v[1]).extra=v[0];
#endif
        return v[1];
    case 45:return node(r,v[0],v[2],0);
    case 46:return node(r,v[1],0,v[0]);
    case 86:case 87:case 88:return 0;
    case 163:
        /* (*p).field and p->field have identical address calculations. */
        if(!v[1]&&NODE(v[0]).op==152)return node(r,NODE(v[0]).l,v[2],1);
        if(!v[1]&&NODE(v[0]).op==160){
            Index sum=node(129,NODE(v[0]).l,NODE(v[0]).r,0);
            return node(r,sum,v[2],1);
        }
        return node(r,v[0],v[2],v[1]);
    case 8:
        if(pointerFn==v[1]&&pointerFn){
#ifdef RETURNS
            if(fnCount==12)error65("return types");
            spelling(NODE(v[1]).l,fnName+12*fnCount);
            fnBase[fnCount++]=v[0];
#else
            longjmp(errors,2);
#endif
        }
        pointerFn=0;aliasCount=fileAliases;
        return node(r,v[1],v[3],v[0]);
    case 62:pointerFn=v[1];return v[1];
    case 63:return v[0];
    case 24:return 2; /* implicit int, e.g. register n */
    case 6:case 15:
        if(localStatic){
            localStatic=0;
            if(r==15)return node(185,v[0],v[2],v[1]);
        }
        if(declaring){
            u8 local=r==15;
            Index id=v[1+local];
            declaring=0;
            if(NODE(id).op==56){
#ifdef BIGTREE
                setExtra(id,v[local]);
#else
                NODE(id).extra=v[local];
#endif
                v[local]=id;
            }else if(NODE(id).op!=164)error65("typedef target");
            if(aliasCount==16)error65("aliases");
            strcpy(aliasAt(aliasCount),candidate);
            aliasType[aliasCount++]=v[local];
            if(local)return v[0];
            fileAliases=aliasCount;
            return 0;
        }
        if(r==15)return node(r,v[0],v[2],v[1]);
        return node(r,v[1],0,v[0]);
    case 28:
        if(v[0]==3||v[1]==3)return v[0]==7||v[1]==7?5:3;
        if(v[0]==7||v[1]==7)return v[0]==1||v[1]==1?1:7;
        error65("type combination");return 0;
    case 61:return v[1];
    case 178:case 57:return v[0];
#ifdef __PCC65__
    default:return reduceRest(r,v);
    }
}
static Index reduceRest(r,v)
u8 r;
Index *v;
{
    switch(r){
#endif
    case 78:return 0; /* declarations, not definitions */
    case 101:case 110:return node(r,v[0],v[1],0);
    case 119:return v[2];
    case 112:return node(r,v[1],0,0);
    case 113:return node(r,0,0,0);
    case 127:return node(r,v[0],v[2],0);
    case 158:return node(r,v[3],0,v[1]);
    case 173:return 2;
    case 169:
        /* A record alias is a node reference. Adding the pointer code
         * to it would select an unrelated reduction two slots later. */
        if(v[0]>7&&v[1])return node(56,0,0,v[0]);
        if(v[0]==7&&v[1])return 4;
        return v[0]+v[1];
    case 58:return node(56,v[0],0,1);
    case 99:return node(r,v[1],v[4],0);
    case 114:return 0;
    case 102:case 103:return node(r,0,0,0);
    case 9:return node(9,v[0],v[1],0);
    case 92:return node(92,v[1],v[2],0);
    
    case 10:case 71:case 74:case 50:case 125:
        return node(r,v[0],v[yylen[r]-1],0);
    case 17:return node(17,v[1],0,v[0]);
    case 22:return v[1];
    case 20:case 23:case 25:case 27:case 72:case 75:case 77:
    case 95:case 122:return v[0];
    case 53:return node(r,v[0],v[2],0);
    case 56:return node(r,v[1],0,0);
    case 59:if(NODE(v[0]).op==59)extraPass|=1;return node(r,v[0],v[2],0);
    case 121:return v[1];
    case 106:case 111:extraPass|=2;return node(r,v[r==106],0,0);
    case 80:extraPass|=1;return node(r,v[0],v[3],0);
    case 81:case 83:return v[0];
    case 82:return node(r,v[0],v[2],0);
    case 79:return node(r,v[0],v[2],0);
    case 100:return node(r,v[0],v[1],v[3]);
    case 118:return node(r,v[2],v[4],0);
    case 126:case 128:case 131:case 133:
        return node(r,v[0],v[2],v[1]);
    case 137:case 138:case 160:return node(r,v[0],v[2],0);
    case 147:return node(r,v[0],v[2],v[4]);
    case 151:return node(r,v[0],0,v[1]);
    case 153:
        if(NODE(v[1]).op==152)return NODE(v[1]).l;
        return node(r,v[1],0,v[0]);
    case 152:case 155:case 156:case 157:return node(r,v[1],0,v[0]);
    case 159:return node(r,0,0,v[2]);
    case 139:case 140:case 141:case 142:case 143:case 144:case 145:case 146:
        return node(r,v[0],v[3],v[1]);
    case 26:localStatic=v[0]==4;return 0;
    case 93:case 90:return 0;
    case 48:case 52:case 60:case 69:case 70:case 94:case 150:
    case 164:case 165:case 167:case 177:case 3:return v[0];
    case 67:return node(r,v[0],v[1],0);
    case 68:return node(r,v[0],0,0);
    
    case 115:case 117:return v[2];
    case 96:case 98:case 116:return node(r,v[0],v[1],0);
    case 97:return node(r,NODE(v[0]).l,NODE(v[0]).r,v[1]);
    case 107:return 0;
    case 104:return node(r,0,0,0);
    case 105:case 154:return node(r,v[1],0,0);
    case 132:case 149:case 129:case 130:case 134:case 135:case 136:
        return node(r,v[0],v[2],0);
    case 124:return v[0];
    case 161:return invocation(r,v[0],0);
    case 162:return invocation(r,v[0],v[1]);
    case 168:return v[1];
    default:if(!yylen[r])return 0;
#ifdef HOST
        fprintf(stderr,"rule %u ",r);
#else
        IRROOT=r;
#endif
        error65("unsupported K&R production");
    }
    return 0;
}
/* Index by the token numbers of V7 cgram.y. */
/* Store the V7 spellings in one string pool. Byte offsets avoid
 * emitting a relocation for every keyword in the native object. */
static char words65[]={
    'i','n','t',0,
    'c','h','a','r',0,
    'r','e','t','u','r','n',0,
    'i','f',0,
    'e','l','s','e',0,
    'w','h','i','l','e',0,
    'f','o','r',0,
    's','i','z','e','o','f',0,
    'r','e','g','i','s','t','e','r',0,
    'a','u','t','o',0,
    's','h','o','r','t',0,
    'e','x','t','e','r','n',0,
    'b','r','e','a','k',0,
    'c','o','n','t','i','n','u','e',0,
    'd','o',0,
    's','w','i','t','c','h',0,
    'c','a','s','e',0,
    'd','e','f','a','u','l','t',0,
    's','t','r','u','c','t',0,
    'u','n','i','o','n',0,
    't','y','p','e','d','e','f',0,
    'u','n','s','i','g','n','e','d',0,
    'l','o','n','g',0,
    'f','l','o','a','t',0,
    'd','o','u','b','l','e',0,
    'g','o','t','o',0,
    's','t','a','t','i','c',0,'e','n','u','m',0
};
static u8 kwStart[]={0,4,9,16,19,24,30,34,41,50,55,61,68,74,83,86,93,98,106,113,119,127,136,141,147,154,159,166};
static char punct[]={'(',')','{','}','[',']',',',';','=',0};
static u8 values[]={2,1,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,1,2,7,3,4,6,2,4,2};
static u8 codes[]={33,33,36,38,39,43,45,48,34,34,33,34,41,42,44,40,47,46,35,35,34,33,33,33,33,37,34,49};
/* Classify a token before conversion. No 32-bit arithmetic is needed
 * to tell whether a decimal, octal or hex integer fits in one word. */
static int needsLong(first, end)
char *first;
char *end;
{
    int n=end-first;
    if(*first!='0')return n>5||(n==5&&strncmp(first,"65535",5)>0);
    if(first[1]=='x'||first[1]=='X'){
        first+=2;
        while(first<end&&*first=='0')first++;
        return end-first>4;
    }
    while(first<end&&*first=='0')first++;
    n=end-first;
    return n>6||(n==6&&*first>'1');
}
static int lex(value)
Index *value;
{
    char *start,*q,c;
    u16 off;u8 k;
    *value=0;
    slide();while(isspace(*cursor)){cursor++;slide();}
    if(!*cursor)return 0;
    start=cursor;off=pageBase+(start-src);c=*cursor++;
    if(isalpha(c)||c=='_'){
        while(isalnum(*cursor)||*cursor=='_'){if(cursor-start>=11)error65("name");cursor++;}
        for(k=0;k<sizeof(codes);k++){
            if(strlen(words65+kwStart[k])==cursor-start&&!strncmp(start,words65+kwStart[k],cursor-start)){
                if(k==20)declaring=1;
                if(k>=22&&k<25)wide=1;
                *value=values[k];
                return codes[k];
            }
        }
        if(declaring){
            memcpy(candidate,start,cursor-start);
            candidate[cursor-start]=0;
        }
        for(k=0;k<aliasCount;k++){
            if(strlen(aliasAt(k))==cursor-start&&!strncmp(start,aliasAt(k),cursor-start)){
                if(!aliasType[k]){
                    *value=node(180,enumValue[k]&255,enumValue[k]>>8,0);
                    return 4;
                }
                *value=aliasType[k];return 33;
            }
        }
        *value=node(164,(u8)off,off>>8,0);return 2;
    }
    if(isdigit(c)||(c=='.'&&isdigit(*cursor))){
        if(c=='0'&&(*cursor=='x'||*cursor=='X')){
            cursor++;if(!isxdigit(*cursor))error65("hex");
            while(isxdigit(*cursor)){if(cursor-start>10)error65("hex");cursor++;}
        }else while(isdigit(*cursor)){if(cursor-start>10)error65("number");cursor++;}
        k=0;
        if(c=='.'||*cursor=='.'){
            k=6;if(c!='.')cursor++;
            while(isdigit(*cursor)){if(cursor-start>16)error65("fraction");cursor++;}
        }
        if(*cursor=='e'||*cursor=='E'){
            cursor++;k=6;
            if(*cursor=='-'||*cursor=='+')cursor++;
            if(!isdigit(*cursor))error65("decimal exponent");
            while(isdigit(*cursor)){if(cursor-start>21)error65("exponent");cursor++;}
        }else if(k){}
        else if(*cursor=='L'||*cursor=='l'){cursor++;k=3;}
        else if(cursor-start>=5&&needsLong(start,cursor))k=3;
        if(k)wide=1;
        *value=node(165,(u8)off,off>>8,k);return 4;
    }
    if(c=='"'){
        while(*cursor&&*cursor!='"'){
            if(cursor-start>=510)error65("string");
            if(*cursor=='\\'&&cursor[1])cursor++;
            cursor++;
        }
        if(!*cursor||cursor-start>510)error65("string");
        cursor++;*value=node(167,(u8)off,off>>8,0);return 3;
    }
    if(c==39&&cursor[0]==92&&cursor[1]&&cursor[2]==39){
        cursor+=3;*value=node(165,(u8)off,off>>8,0);return 4;
    }
    if(c=='\''&&cursor[0]&&cursor[1]=='\''){
        cursor+=2;*value=node(165,(u8)off,off>>8,0);return 4;
    }
    if(c=='.')return 32;
    if(c=='-'&&*cursor=='>'){cursor++;*value=1;return 32;}
    if(c=='?'||c==':')return c=='?'?21:22;
    if(c=='/'||c=='%'){*value=c;return 28;}
    if(c=='<'||c=='>'){
        *value=c;
        if(*cursor==c){cursor++;return 29;}
        if(*cursor=='='){cursor++;*value=c=='<'?'l':'g';}
        return 26;
    }
    if((c=='='||c=='!')&&*cursor=='='){cursor++;*value=c;return 27;}
    if(c=='!'||c=='~'){*value=c;return 31;}
    if(*cursor==c){
        if(c=='&'||c=='|'){cursor++;return c=='&'?23:24;}
        if(c=='+'||c=='-'){cursor++;*value=c;return 30;}
    }
    if((q=strchr(punct,c))!=0)return 50+(q-punct);
    if(c=='*')return 11;
    if(c=='+')return 6;
    if(c=='-')return 8;
    if(c=='&')return 14;
    if(c=='|')return 17;
    if(c=='^')return 19;
    error65("token");return 0;
}
#if !defined(HOST) && !defined(BIGTREE)
/* Store a completed tree, keeping declarations below the watermark.
 * Parser lookahead can already own one NAME belonging to the next unit. */
static PROC spillTree(root)
u8 root;
{
    NODE(0).op=root;NODE(0).l=used;NODE(0).r=0;
    savePage((char*)IR,512);
    savePage((char*)IR+512,512);
}
#endif
static PROC parse65()
{
    int token=-1,r,a,nt,state;
#ifdef FASTLR
    u16 pair;
#endif
    u8 sp=0;
    Index val=0,v;
#if !defined(HOST) && !defined(BIGTREE)
    u8 watermark=6,definition,nextName;
#endif
    states[0]=0;vals[0]=0;cursor=src;used=6; /* reserve primitive type codes */
    for(;;){
        state=states[sp];
#ifdef FASTLR
        /* Adjacent shift/reduce bytes share one immutable lookup.
         * Token spelling can temporarily reuse the input table cache. */
        pair=lrPair[state];
        r=(u8)pair==255?pair>>8:0;
#else
        r=yydefred[state];
#endif
        if(!r){
            if(token<0)token=lex(&val);
            if(state==1&&!token){
#ifdef BIGTREE
                INFO->root=vals[sp];return;
#else
                IRROOT=vals[sp];
#ifndef HOST
                if(STORE->count!=STORE->treeStart&&IRROOT)spillTree(IRROOT);
#endif
                IRMAGIC=153;return;
#endif
            }
#ifdef FASTLR
            a=action(lrShift[(u8)pair],token);
#else
            a=action(table(4096+2*state),token);
#endif
            if(a>=0){v=val;token=-1;goto push;}
#ifdef FASTLR
            r=action(lrReduce[pair>>8],token);
#else
            r=action(table(4097+2*state),token);
#endif
            if(r<=0){
#ifdef HOST
                fprintf(stderr,"offset %lu before %.42s ",(unsigned long)(cursor-src),cursor);
#else
                os->decimal(pageBase+(cursor-src));
#endif
                error65("syntax");
            }
        }
        sp-=yylen[r];
        v=reduce65(r,vals+sp+1);
#if !defined(HOST) && !defined(BIGTREE)
        if(r==1){
            definition=vals[sp+2];
            nextName=token==2;
            if(NODE(definition).op!=8)watermark=used-nextName;
            else{
                /* Preserve the fast path for a single small function. */
                if(token<0){
                    slide();while(isspace(*cursor)){cursor++;slide();}
                }
                if(token>0||*cursor||STORE->count!=STORE->treeStart){
                    spillTree(v);
                    used=watermark;v=0;
                    if(nextName){if(used+1!=val)memcpy(&NODE(used+1),&NODE(val),sizeof(Node));val=++used;}
                }
            }
        }
#endif
        nt=yylhs[r];
#ifdef FASTLR
        a=transition(nt,states[sp]);
#else
        a=action(yygindex[nt],states[sp]);
        if(a<0)a=yydgoto[nt];
#endif
push:   if(++sp==STACKMAX)error65("parser stack");
        states[sp]=a;vals[sp]=v;
    }
}
#ifdef HOST
int generate65();
int main(argc, argv)
int argc;
char **argv;
{
    FILE *f;
    if(argc!=3||!(f=fopen(argv[1],"rb")))return 2;
    if(fread(big,2,4864,f)!=4864)return 2;
    fclose(f);f=fopen(argv[2],"rb");
    if(!f||fread(src,1,65535,f)>65534)return 2;
    fclose(f);
    if(setjmp(errors))return 1;
    parse65();if(wide)error65("wide types require native pccw");return generate65(src);
}
#else
int program(argc, argv)
int argc;
char **argv;
{
    if(argc!=3||memcmp((char*)0x7100,"PCC!",4))return 1;
    switch(setjmp(errors)){
    case 0:break;
#ifndef BIGTREE
    case 2:
        /* Compact spills reuse the command marker. Restore it before
         * restarting the parser with 16-bit indices. */
        memcpy((char*)0x7100,"PCC!",4);
        os->command="/bin/pcc16";goto resume;
#endif
    default:freePages();return 1;
    }
#ifndef FASTLR
    ino=vol->find("/lib/pcc.tbl");
    if(!ino)error65("missing tables");
#endif
#ifdef BIGTREE
    STORE->count=STORE->treeStart;
    INFO->first=STORE->count;
    oldPage=255;
#endif
    sourceBlock(0,src);sourceBlock(1,src+512);
    IRMAGIC=0;parse65();
#ifdef BIGTREE
    syncOld();
    savePage((char*)TAIL,512);
    INFO->count=used;INFO->wide=wide;INFO->extra=extraPass;
    os->command="/bin/pccpack";
#else
    NODE(0).l=used;NODE(0).r=0;
    NODE(0).extra=wide;
    os->command=extraPass?"/bin/pccx":wide?"/bin/pccw":"/bin/pcc2";
resume:
#endif
    os->arguments[1]=' ';os->monitor->m->refresh=7;
    return 0;
}
#endif
