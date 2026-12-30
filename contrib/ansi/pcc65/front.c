/* LR engine for V7 mip/cgram.y. Large byacc tables are paged from V7.
 * The semantic actions below implement K&R and the first ANSI declarator subset. */
#define PASS_ONE
#ifdef __PCC65__
#define FLATIR 1
#endif
#include "tree.h"
#include "grammar.h"
static u16 used;
#ifdef BIGTREE
static u16 externalCount;
#endif
#ifdef BIGTREE
#include "large.h"
typedef u16 Index;
#undef NODE
#define NODE(id) (*largeAt(id))
#define STACKMAX 72
#define PTR_TYPE 0x8000U
#else
typedef u8 Index;
#define STACKMAX 96
#define PTR_TYPE 128
#endif
#define VOID_TYPE ((Index)-1)
#ifdef HOST
static u16 states[96];
static u8 vals[96];
#else
/* The two grammar cache pages end at $0dff. */
#if !defined(PCC_BRK32) && !defined(__PCC65__)
#define PARSE_WORK (PCC_WORK+0x418u)
#else
#define PARSE_WORK (PCC_WORK+0x400u)
#endif
#define states ((u16*)PARSE_WORK)
#define vals ((Index*)(PARSE_WORK+2*STACKMAX))
#endif
static char *cursor;
static u8 wide,extraPass;
#if !defined(HOST) && !defined(BIGTREE)
static u8 droppedProto;
#endif
#ifndef HOST
#if !defined(PCC_BRK32) && !defined(__PCC65__)
#define SHORT_INPUT
#define src ((char*)PCC_WORK)
#define GRAMBUF ((char*)(PCC_WORK+0x218u))
#ifndef BIGTREE
#define THIRD_CACHE
static int thirdTable[256];
static u8 pccTags[2];
#else
static u8 pccTags[1];
#endif
#else
#define src ((char*)PCC_SOURCE)
#endif
static u16 pageBase;
/* One page of lookahead keeps tokens contiguous across page boundaries. */
#ifdef SHORT_INPUT
static void loadSource(void)
{
    sourceBlock(pageBase>>9,src);
    sourceBlock((pageBase>>9)+1,GRAMBUF);
    memcpy(src+512,GRAMBUF,24);
    pccTags[0]=0;
}
#endif
static PROC slide()
{
    if(cursor>=src+512){
        cursor-=512;pageBase+=512;
#ifdef SHORT_INPUT
        loadSource();
#else
        memcpy(src,src+512,512);
        sourceBlock((pageBase>>9)+1,src+512);
#endif
    }
}
#else
#define slide()
#define pageBase 0
#endif
#ifdef HOST
PccTree tree;
static short big[YYWORDS];
#define table(i) big[i]
#elif defined(PCC_BRK32)
#ifdef PCC_OVERLAY
#pragma rodata-name (push, "OV0")
#endif
#include "brk-tables.h"
#ifdef PCC_OVERLAY
#pragma rodata-name (pop)
#endif
#define tableSlot(s) ((int*)PCC_WORK+((u16)(s)<<8))
static int table(u16 index)
{
    u8 page=index>>8,width=p32pages[page].width,shift;
    u16 pos=(u16)(u8)index*width,value;
    const u8 *p=p32bits+p32pages[page].off+(pos>>3);
    shift=pos&7;
    value=((u16)p[0]+((u16)p[1]<<8))>>shift;
    if(shift+width>16)value|=(u16)p[2]<<(16-shift);
    value&=((u16)1<<width)-1;
    if(p32pages[page].dict>=0)return p32dict[p32pages[page].dict+value];
    return p32pages[page].bias+value;
}
#else
static u16 ino;
#ifdef THIRD_CACHE
#define tableSlot(s) ((s)?thirdTable:(int*)GRAMBUF)
#elif defined(SHORT_INPUT)
#define tableSlot(s) ((int*)GRAMBUF)
#else
#define tableSlot(s) ((int*)PCC_WORK+((u16)(s)<<8))
#endif
#ifndef SHORT_INPUT
static u8 pccTags[2];
#endif
#ifndef BIGTREE
static u16 tablePages[2];
#endif
static int table(index)
u16 index;
{
    u8 page=index>>8;
#ifdef SHORT_INPUT
#ifdef THIRD_CACHE
    u8 slot=index<YYSTATES;
#else
    u8 slot=0;
#endif
#else
    u8 slot=index>=YYCHECK&&index<YYSTATES;
#endif
    if(pccTags[slot]!=page+1){
#ifdef BIGTREE
        if(vol->read(ino,(u16)page*512,tableSlot(slot),512)!=512)error65("pcc.tbl");
#else
        /* Compute the AUX directory only on misses, not for each word. */
        u8 bank=page>>4,low=page&15;
        u16 mask=((u16)1)<<low;
        if(tablePages[bank]&mask){
            os->aux(1,os->monitor->bankmap[bank+2],0x20+2*low,tableSlot(slot));
        }else{
            if(vol->read(ino,(u16)page*512,tableSlot(slot),512)!=512)error65("pcc.tbl");
            if(*os->banks>bank+2){
                os->aux(2,os->monitor->bankmap[bank+2],0x20+2*low,tableSlot(slot));
                tablePages[bank]|=mask;
            }
        }
#endif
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
    if(!base||i<0||i>=YYTABLELEN)return -1;
#ifdef SHORT_INPUT
    i*=2;
    if(table(i+1)!=token)return -1;
    return table(i);
#else
    if(table(YYCHECK+i)!=token)return -1;
    return table(YYTABLE+i);
#endif
}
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
    if(++used>254){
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
#define aliasAt(i) ((char*)(PARSE_WORK+0x120u)+12*(i))
#endif
#ifdef HOST
static char candidate[12];
#else
#define candidate ((char*)(PCC_STATE+0x402u))
#endif
#if defined(SHORT_INPUT) && defined(BIGTREE)
/* Alias metadata is local to the parser; the gap after TreeInfo is
 * not used until the next pass. 32 bytes, ending before PageStore. */
#define aliasType ((Index*)(PCC_STATE+0x490u))
#else
static Index aliasType[16];
#endif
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
static u16 enumNext;
#if defined(SHORT_INPUT) && defined(BIGTREE)
/* Signature hash occupies $7520..$755f, TreeInfo begins at $7580. */
#define enumValue ((u16*)(PCC_STATE+0x460u))
#else
static u16 enumValue[16];
#endif
static PROC spelling(id, out)
Index id;
char *out;
{
    u16 off=NODE(id).l+256*NODE(id).r;
    char *p;
    u8 len=0;
#ifdef HOST
    p=src+off;
#else
    if(off>=pageBase && off-pageBase<512)p=src+(off-pageBase);
    else {
        p=(char*)tableSlot(0);
#ifndef PCC_BRK32
        pccTags[0]=0;
#endif
        sourceBlock(off>>9,p);
#ifndef SHORT_INPUT
#ifndef PCC_BRK32
        pccTags[1]=0;
#endif
        if((off&511)>500)sourceBlock((off>>9)+1,p+512);
#endif
        p+=off&511;
    }
#endif
    while(isalnum(*p)||*p=='_'){
        if(len++==11)error65("identifier length");
        *out++=*p++;
#ifdef SHORT_INPUT
        /* A cold name can cross one sector; resident source already
         * has 24 bytes of lookahead and never reaches this boundary. */
        if(p==GRAMBUF+512){sourceBlock((off>>9)+1,GRAMBUF);p=GRAMBUF;}
#endif
    }
    *out=0;
}
/* File-scope signatures survive compact-tree spills. X80 uses
 * hash chains with 32 bucket heads, not a 32-entry table. Records
 * beyond the first are materialised in the faralloc-reserved bank
 * suffix and then V7. The bootstrap/non-X80 paths are unchanged. */
#if !defined(HOST) && !defined(PCC_BRK32) && !defined(__PCC65__)
#define X80_SIG_ARENA

#endif
#if defined(PCC_BRK32) && defined(PCC_OVERLAY)
#ifndef PCC_SIG_LIMIT
#define PCC_SIG_LIMIT 128
#endif
#define MAXSIG PCC_SIG_LIMIT
#elif defined(PCC_BRK32)
#define MAXSIG 24
#else
#define MAXSIG 12
#endif
#define INLINE_ARGS 15
#ifdef X80_SIG_ARENA
/* The biased byte offset encodes at most 63 ABI words.
 * List traversal is iterative; the hardware stack remains finite. */
#define ABI_WORDS 63
#define TYPEBUF 64
#define FIXED(c) ((c)&127)
#else
#define TYPEBUF 15
#define FIXED(c) ((c)&15)
#endif
typedef struct {
    char name[12];
    Index result;
    u8 count,types[INLINE_ARGS];
#ifdef X80_SIG_ARENA
    u16 previous;
#ifndef BIGTREE
    u8 pad;
#endif
#endif
} AnsiSig;
#ifdef X80_SIG_ARENA
/* These two 32-byte slots are free during the frontend; pccx reuses
 * the first slot for its continuation after sigClose clears it. */
#define sigFirst (*(AnsiSig*)(PCC_STATE+0x4c0u))
static u16 sigCount,fileSigCount;
static u16 sigIno,sigFound;
#define sigTmp (*(AnsiSig*)(PCC_STATE+0x4e0u))
#define sigHead ((u16*)(PCC_STATE+0x420u))
#define SIGRAM (*(u8*)(PCC_STATE+0x4bcu))
#define SIGPATH "/tmp/.pca.sig"
/* Record addresses use a 32-byte stride, even for the compact frontend. */
static u8 sigHash(char *name)
{
    u8 h=0;
    while(*name)h=h*3+*name++;
    return h&31;
}
static void sigClose(void)
{
    if(sigIno)vol->unlink(SIGPATH,0);
    /* The later initializer pass owns this word after parsing. */
    *(u16*)(PCC_STATE+0x4c0u)=0;
}
/* Bank pages were reserved by the X80 faralloc pass. Disk records are
 * transferred individually, avoiding a 512-byte read per cold lookup. */
static AnsiSig *sigAt(u16 i,u8 write)
{
    u8 page,frame;
    if(!i)return &sigFirst;
    --i;
    if((i>>4)<SIGRAM){
        page=i>>4;frame=STORE->ram+page;
        if(pccTags[0]!=(128|page)){
            os->aux(1,PHYSICAL(frame),ADDRESS(frame),tableSlot(0));
            pccTags[0]=128|page;
        }
        return (AnsiSig*)((char*)tableSlot(0)+((i&15)<<5));
    }
    if(!write&&vol->read(sigIno,(u16)(i-16*SIGRAM)*32,&sigTmp,32)!=32)
        error65("signature read");
    return &sigTmp;
}
/* A signature with more than INLINE_ARGS types occupies preceding
 * 32-byte vector records followed by the ordinary hashed header.
 * A scope rollback discards the header and its vector together. */
static u8 sigBlocks(u8 count)
{
    if(count==255||FIXED(count)<=INLINE_ARGS)return 0;
    return (FIXED(count)+31)>>5;
}
static void sigWrite(void *value)
{
    AnsiSig *s=sigAt(sigCount,1);
    u16 i;
    u8 frame;
    memcpy(s,value,32);
    if(sigCount){
        i=sigCount-1;
        if((i>>4)<SIGRAM){
            frame=STORE->ram+(i>>4);
            os->aux(2,PHYSICAL(frame),ADDRESS(frame),tableSlot(0));
        }else{
            i-=16*SIGRAM;
            if(i>=2047)error65("signature file full");
            if(!sigIno){
                if(vol->find(SIGPATH))error65("signature scratch");
                sigIno=vol->create(SIGPATH,0);
                if(!sigIno)error65("signature scratch");
            }
            if(vol->write(sigIno,i*32,s,32)!=32)error65("signature write");
        }
    }
    sigCount++;
}
static void sigSave(AnsiSig *sample,u8 *types)
{
    u8 blocks=sigBlocks(sample->count),h=sigHash(sample->name);
    sample->previous=sigHead[h];
    if(blocks){
        sigWrite(types);
        if(blocks==2)sigWrite(types+32);
    }
    sigWrite(sample);
    sigHead[h]=sigCount;
}
static void sigTypes(AnsiSig *sig,u8 *types)
{
    u8 blocks=sigBlocks(sig->count);
    if(blocks){
        memcpy(types,sigAt(sigFound-blocks,0),32);
        if(blocks==2)memcpy(types+32,sigAt(sigFound-1,0),32);
    }else memcpy(types,sig->types,INLINE_ARGS);
}
#else
static AnsiSig sigs[MAXSIG];
static u8 sigCount,fileSigCount;
#endif
static u8 voidBody,vaOffset;
static Index vaLast;
static AnsiSig *findSig(char *name)
{
    u16 i;
    if(!sigCount)return 0;
    #ifdef X80_SIG_ARENA
    {
        AnsiSig *s;
        for(i=sigHead[sigHash(name)];i;i=s->previous){
            s=sigAt(i-1,0);
            if(!strcmp(name,s->name)){sigFound=i-1;return s;}
        }
    }
#else
    for(i=0;i<sigCount;i++)if(!strcmp(name,sigs[i].name))return sigs+i;
#endif
    return 0;
}
/* Grammar builds left-associated parameter lists. Walk them without
 * recursion so a long prototype does not exhaust compiler page one. */
static void signatureTypes(Index id,AnsiSig *sig,u8 *types)
{
    Index walk,d;
    u8 t,words=0;
    while(id){
        walk=id;
        if(NODE(id).op==10){walk=NODE(id).r;id=NODE(id).l;}
        else id=0;
        t=NODE(walk).extra;d=NODE(walk).l;
        if(d&&NODE(d).op==56)t|=128;
#ifdef X80_SIG_ARENA
        words+=t==6?4:t>=3&&t<=5?2:1;
        if(words>ABI_WORDS)error65("parameter stack capacity");
#else
        if(sig->count==TYPEBUF)error65("parameter stack capacity");
#endif
        types[sig->count++]=t;
    }
}
static u8 declareAnsi(fn, result, definition)
Index fn;
Index result;
u8 definition;
{
    AnsiSig sample,*old;
    u8 types[TYPEBUF],prior[TYPEBUF];
    Index pair=NODE(fn).r,name=NODE(fn).l;
    u8 i,wideSig;
    if(result==VOID_TYPE)result=0;
    else if(!result)result=2; /* implicit int, as in the original dialect */
    if(definition!=2&&result>7)error65("ANSI result");
    if(pointerFn==fn){
        if(!result)result=1; /* generic data pointer: byte-address ABI */
        if(definition!=2&&result>2&&result!=7)error65("ANSI pointer");
        result|=PTR_TYPE;
    }
    memset(types,0,TYPEBUF);
    sample.result=result;
    sample.count=definition==2?255:0;
    if(pair&&definition!=2){
        signatureTypes(NODE(pair).r,&sample,types);
        if(NODE(fn).extra){
            if(!sample.count)error65("variadic fixed parameter");
            sample.count|=128;
        }
    }
    /* Wide variadic fixed parameters require a distinct stack ABI. */
    if(sample.count!=255&&(sample.count&128)){
        if(sample.result>=3&&sample.result<=6)error65("wide variadic result");
        for(i=0;i<FIXED(sample.count);i++)
            if(types[i]>=3&&types[i]<=6)error65("wide variadic prototype");
    }
    spelling(name,sample.name);
    wideSig=sample.result>=3&&sample.result<=6;
    if(sample.count!=255)
        for(i=0;i<FIXED(sample.count);i++)if(types[i]>=3&&types[i]<=6)wideSig=1;
    old=findSig(sample.name);
    if(old){
        if(old->count!=sample.count||old->result!=sample.result)
            error65("conflicting prototype");
        if(sample.count!=255){
#ifdef X80_SIG_ARENA
            sigTypes(old,prior);
#else
            memcpy(prior,old->types,INLINE_ARGS);
#endif
            if(memcmp(prior,types,FIXED(sample.count)))error65("conflicting prototype");
        }
        return wideSig;
    }
    memcpy(sample.types,types,INLINE_ARGS);
#ifdef X80_SIG_ARENA
    sigSave(&sample,types);
#else
    if(sigCount==MAXSIG)error65("ANSI signatures full");
    old=sigs+sigCount;
    memcpy(old,&sample,sizeof(sample));sigCount++;
#endif
    return wideSig;
}
static u8 argCount(id)
Index id;
{
    u8 n=0;
    if(!id)return 0;
    while(NODE(id).op==125){if(++n==255)error65("argument count");id=NODE(id).l;}
    return n+1;
}
static Index convertActual(Index id,u8 *types,u8 fixed,u8 n)
{
    Index part=id,parent=0,leaf,value;
    u8 right;
    while(part){
        right=NODE(part).op==125;
        leaf=right?NODE(part).r:part;
        if(n<=fixed&&types[fixed-n]==1){
            value=node(158,leaf,0,1);
            if(!right&&!parent)return value;
            leaf=right?part:parent;
            if(right)NODE(leaf).r=value;else NODE(leaf).l=value;
#ifdef BIGTREE
            if(INFO->first+(leaf>>6)!=STORE->count)dirty=1;
#endif
        }
        if(!right)break;
        --n;parent=part;part=NODE(part).l;
    }
    return id;
}
static Index invocation(op, target, args)
u8 op;
Index target;
Index args;
{
    Index id;
    AnsiSig *sig=0;
    u8 types[TYPEBUF];
    /* The first parameter is saved from AX below the return address.
     * Further arguments are contiguous words above that address. */
    if(NODE(target).op==164){
        char name[12];
        spelling(target,name);
        if(!strcmp(name,"__vastart")){
            Index ap,last,addr;
            char expected[12];
            if(!vaOffset||argCount(args)!=2)error65("va_start context");
            ap=NODE(args).l;last=NODE(args).r;
            if(NODE(last).op!=164)error65("va_start parameter");
            spelling(vaLast,expected);spelling(last,name);
            if(strcmp(expected,name))error65("va_start parameter");
            addr=node(153,last,0,0);
            addr=node(158,addr,0,3);
            return node(149,ap,node(129,addr,node(180,vaOffset,0,0),0),0);
        }
        sig=findSig(name);
    }
    if(sig){
        Index base=sig->result;
        if(sig->count!=255){
            u8 n=argCount(args),fixed=FIXED(sig->count);
            if(n<fixed||(!(sig->count&128)&&n!=fixed))error65("argument count");
#ifdef X80_SIG_ARENA
            sigTypes(sig,types);
#else
            memcpy(types,sig->types,INLINE_ARGS);
#endif
            args=convertActual(args,types,fixed,n);
        }
        id=node(op,target,args,0);
        if(base&PTR_TYPE){
            base&=~PTR_TYPE;
            if(base>7)base=node(56,0,0,base);
            else base=base==1?3:4;
            return node(158,id,0,base);
        }
        /* Plain char is unsigned on this target. Apply the declared
         * result width even if the callee left a wider value in AX. */
        if(base==1||base==7)return node(158,id,0,base);
    }
    return sig?id:node(op,target,args,0);
}
#ifdef __PCC65__
/* Keep each dispatch table and its cases inside one 12 KiB module. */
static Index reduceRest();
#endif
/* Simple reductions are bytecode in pcc.tbl. This replaces repeated
 * call sequences with one decoder, preserving the historical IR opcodes. */
#ifdef SHORT_INPUT
#include "action-fast.h"
/* The most common reductions need no grammar-page access. */
static u16 reductionAction(u8 rule)
{
    u8 code=(fastActions[rule>>2]>>((rule&3)*2))&3;
    if(!code)return 0;
    if(code==1)return 0x1001;
    if(code==2)return 0x2130;
    return table(YYACTIONS+rule);
}
#else
#define reductionAction(rule) table(YYACTIONS+(rule))
#endif
#define ARG(n) ((n)?v[(n)-1]:0)
static Index reduce65(r, v)
u8 r;
Index *v;
{
    u16 actionCode=reductionAction(r);
    u8 left=(actionCode>>8)&15,right=(actionCode>>4)&15,extra=actionCode&15;
    if(actionCode&0x1000){
        if(actionCode&0x2000)return extra;
        return ARG(extra);
    }
    if(actionCode&0x2000)return node(r,ARG(left),ARG(right),ARG(extra));
    switch(r){
    case 1:if(!v[1])return v[0]; /* no code node for narrow prototypes */
    case 12:return v[0]?node(r,v[0],v[1],0):v[1];
    case 5:localStatic=0;fileAliases=aliasCount;return v[0]==2?0:node(5,v[0],0,0);
    case 7:
        localStatic=0;
        voidBody=v[-2]==VOID_TYPE&&pointerFn!=v[-1];
        vaOffset=0;
        if(NODE(v[-1]).op==186){
            Index fn=v[-1],pair=NODE(fn).r;
            declareAnsi(fn,v[-2],1);
            if(NODE(fn).extra&&pair){
                vaLast=NODE(pair).l;
                vaOffset=NODE(vaLast).op==71?2:4;
                while(NODE(vaLast).op==71)vaLast=NODE(vaLast).r;
            }
        }
        fileSigCount=sigCount;
        return 0;
    case 14:localStatic=0;return v[0];
    /* V7 cgram.y enum productions. A zero alias type marks an integer
     * constant. Store its value independently of the current IR window. */

    case 34:case 35:enumNext=0;return 0;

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

    case 40:return node(r,v[0],v[2],NODE(v[0]).extra);

    case 43:
#ifdef BIGTREE
        setExtra(v[1],v[0]);
#else
        NODE(v[1]).extra=v[0];
#endif
        return v[1];

    case 163:
        /* (*p).field and p->field have identical address calculations. */
        if(!v[1]&&NODE(v[0]).op==152)return node(r,NODE(v[0]).l,v[2],1);
        if(!v[1]&&NODE(v[0]).op==160){
            Index sum=node(129,NODE(v[0]).l,NODE(v[0]).r,0);
            return node(r,sum,v[2],1);
        }
        return node(r,v[0],v[2],v[1]);
    case 8:
        /* An ANSI parameter list cannot also have K&R declarations. */
        if(NODE(v[1]).op==186&&NODE(v[3]).l)
            error65("ANSI args");
#ifdef X80_SIG_ARENA
        while(sigCount>fileSigCount){
            AnsiSig *s=sigAt(--sigCount,0);
            sigHead[sigHash(s->name)]=s->previous;
            sigCount-=sigBlocks(s->count);
        }
#else
        sigCount=fileSigCount;
#endif
        if(pointerFn==v[1]&&pointerFn){
#ifdef RETURNS
            if(NODE(v[1]).op!=186)declareAnsi(v[1],v[0],2);
#else
            longjmp(errors,2);
#endif
        }
        if(NODE(v[1]).op==186){
            /* The pair carries the name list and typed declarations.
             * Lower to the same wire format as a K&R function body. */
            Index pair=NODE(v[1]).r,name=NODE(v[1]).l;
            if(pair){
                if(NODE(pair).extra)error65("unnamed parameter");
                v[3]=node(9,NODE(pair).r,NODE(v[3]).r,0);
                v[1]=node(67,name,NODE(pair).l,0);
            }else v[1]=node(68,name,0,0);
        }
        pointerFn=0;aliasCount=fileAliases;voidBody=0;vaOffset=0;
        if(v[0]==VOID_TYPE)v[0]=2;
        return node(r,v[1],v[3],v[0]);
    case 62:pointerFn=v[1];return v[1];

 /* implicit int, e.g. register n */
    case 6:case 15:
        if(NODE(v[r==6?1:2]).op==186){
            Index fn=v[r==6?1:2],type=v[r==6?0:1],pair;
            u8 wideSig=declareAnsi(fn,type,0);
            pointerFn=0;
            if(r==15){
                if(wideSig)error65("wide local prototype");
                return v[0];
            }
            if(!wideSig){
#if !defined(HOST) && !defined(BIGTREE)
                droppedProto=1;
#endif
                return 0;
            }
            pair=NODE(fn).r;
            return node(188,NODE(fn).l,pair?NODE(pair).r:0,type==VOID_TYPE?2:type);
        }
        if(v[r==6?0:1]==VOID_TYPE){
            if(NODE(v[r==6?1:2]).op!=56)error65("void object");
            v[r==6?0:1]=1; /* representation of a generic object pointer */
        }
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
    /* Each ANSI parameter pair has a K&R name and declaration tree.
     * The pair is temporary; the code generator sees no new nodes. */
    case 179:case 180:return node(186,v[0],r==179?v[1]:0,0);
    case 181:return v[0];
    case 182:{
        Index names=node(71,NODE(v[0]).l,NODE(v[2]).l,0);
        Index decls=node(10,NODE(v[0]).r,NODE(v[2]).r,0);
        return node(187,names,decls,NODE(v[0]).extra|NODE(v[2]).extra);
    }
    case 183:case 184:case 185:case 186:{
        Index name=r>=185?0:v[r==184?2:1],decl=name,type=v[0];
        if(type==VOID_TYPE&&(r==184||r==186))type=1;
        if(type!=1&&type!=2&&type!=3&&type!=4&&type!=5&&type!=6&&type!=7)
            error65("ANSI args");
        if(r==184||r==186){
            if(type!=1&&type!=2&&type!=7)error65("ANSI pointer");
            decl=node(56,name,0,0);
        }
        decl=node(17,decl,0,type);
        return node(187,name,decl,!name);
    }
    case 188:return node(186,v[0],v[1],1);
    case 187:return VOID_TYPE; /* void result, not an object representation */
    case 105:
        if(voidBody)error65("void return value");
        return node(105,v[1],0,0);
    case 78:
        return NODE(v[0]).op==186?v[0]:0; /* retain ANSI prototypes */

    case 169:
        if(v[0]==VOID_TYPE){
            return v[1]?3:2; /* discard result / generic data pointer ABI */
        }
        /* A record alias is a node reference. Adding the pointer code
         * to it would select an unrelated reduction two slots later. */
        if(v[0]>7&&v[1])return node(56,0,0,v[0]);
        if(v[0]==7&&v[1])return 4;
        return v[0]+v[1];
    case 58:return node(56,v[0],0,1);

    case 10:case 71:case 74:case 50:case 125:
        return node(r,v[0],v[((u8)table(YYRULES+r))-1],0);

    case 59:if(NODE(v[0]).op==59)extraPass|=1;return node(r,v[0],v[2],0);

    case 106:case 111:extraPass|=2;return node(r,v[r==106],0,0);
    case 80:extraPass|=1;return node(r,v[0],v[3],0);

    case 153:
        if(NODE(v[1]).op==152)return NODE(v[1]).l;
        return node(r,v[1],0,v[0]);

    case 26:localStatic=v[0]==4;return 0;

    case 97:return node(r,NODE(v[0]).l,NODE(v[0]).r,v[1]);

    case 161:return invocation(r,v[0],0);
    case 162:return invocation(r,v[0],v[1]);

    default:if(!((u8)table(YYRULES+r)))return 0;
#ifdef HOST
        fprintf(stderr,"rule %u ",r);
#else
        IRROOT=r;
#endif
        error65("unsupported rule");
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
    's','t','a','t','i','c',0,'e','n','u','m',0,'v','o','i','d',0
};
static u8 kwStart[]={0,4,9,16,19,24,30,34,41,50,55,61,68,74,83,86,93,98,106,113,119,127,136,141,147,154,159,166,171};
static char punct[]={'(',')','{','}','[',']',',',';','=',0};
/* Token minus 32 in the high five bits, semantic value in the low three. */
static u8 codes[]={10,9,34,50,58,90,106,130,18,18,10,18,74,82,98,66,122,114,24,25,18,15,11,12,14,42,20,138,216};
/* Classify a token before conversion. No 32-bit arithmetic is needed
 * to tell whether a decimal, octal or hex integer fits in one word. */
#if defined(__CC65__) && !defined(PCC_BRK32)
extern u8 __fastcall__ pcaliteral(char *,u8,u8);
#define needsLong pcaliteral
#else
static u8 needsLong(char *first,u8 n,u8 uns)
{
    u8 base=8;
    if(*first!='0')return n>5||(n==5&&strncmp(first,uns?"65535":"32767",5)>0);
    if((first[1]|32)=='x'){first+=2;n-=2;base=16;}
    while(n&&*first=='0'){first++;n--;}
    if(base==16)return n>4;
    return n>6||(n==6&&*first>'1');
}
#endif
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
            q=words65+kwStart[k];
            if(*q==c&&!strncmp(start,q,cursor-start)&&!q[cursor-start]){
                if(k==20)declaring=1;
                if(k>=22&&k<25)wide=1;
                *value=codes[k]&7;
                return (codes[k]>>3)+32;
            }
        }
        if(declaring){
            memcpy(candidate,start,cursor-start);
            candidate[cursor-start]=0;
        }
        for(k=0;k<aliasCount;k++){
            if(!strncmp(start,aliasAt(k),cursor-start)&&!aliasAt(k)[cursor-start]){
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
        }else while(isdigit(*cursor)){if(cursor-start>11)error65("number");cursor++;}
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
        }
        if(k){
            if((*cursor|32)=='f'){cursor++;k=4;}
            else if((*cursor|32)=='l')cursor++;
        }
        else if((*cursor|32)=='l'||(*cursor|32)=='u'){
            k=(*cursor++|32)=='l'?3:7;
            if((k==3&&(*cursor|32)=='u')||(k==7&&(*cursor|32)=='l')){
                cursor++;k=5;
            }else if(k==7&&needsLong(start,cursor-start-1,1))k=5;
        }else if(cursor-start>=5&&needsLong(start,cursor-start,0))k=3;
        if(k&&k!=7)wide=1;
        *value=node(165,(u8)off,off>>8,k);return 4;
    }
    if(c=='"'||c==39){
        k=0;
        for(;;){
            while(*cursor&&*cursor!=c){
                if(pageBase+(cursor-src)-off>=510)error65("string");
                if(*cursor=='\\'&&cursor[1])cursor++;
                cursor++;slide();
            }
            if(!*cursor||pageBase+(cursor-src)-off>510)error65("string");
            cursor++;
            if(c==39)break;
            k++;
            /* Keep one source offset for an adjacent literal sequence.
             * The generator decodes each component independently. */
            slide();while(isspace(*cursor)){cursor++;slide();}
            if(*cursor!='"')break;
            cursor++;
        }
        *value=node(c==39?165:167,(u8)off,off>>8,k);
        return c==39?4:3;
    }
    if(c=='.'){
        if(cursor[0]=='.'&&cursor[1]=='.'){cursor+=2;return 60;}
        return 32;
    }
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
    if(wide&&used>155)longjmp(errors,2);
    NODE(0).op=root;NODE(0).l=used;NODE(0).r=0;
    savePage((char*)IR,512);
    savePage((char*)IR+512,512);
}
#endif
/* Rolling parser window. Spill the lower half only when it is full.
 * Keep enough predecessors resident for mid-rule actions v[-2], v[-1].
 * The spill file is a LIFO; its high-water mark may be reused.
 * At 128 KiB no extra AUX bank is required.
 */
#define STACK_CHUNK (STACKMAX/2)
#define STATE_BYTES (2*STACK_CHUNK)
#define VALUE_BYTES (sizeof(Index)*STACK_CHUNK)
#define CHUNK_BYTES (STATE_BYTES+VALUE_BYTES)
#if (defined(SHORT_INPUT) && defined(BIGTREE)) || defined(HOST)
static u16 stackBytes;
#ifdef HOST
static FILE *stackFile;
static void stackClose(void)
{
    if(stackFile)fclose(stackFile);
    stackFile=0;stackBytes=0;
}
static void stackIO(u8 write,void *buf,u16 pos,u16 bytes)
{
    if(!stackFile)stackFile=tmpfile();
    if(!stackFile||fseek(stackFile,pos,SEEK_SET)||
       (write?fwrite(buf,1,bytes,stackFile):fread(buf,1,bytes,stackFile))!=bytes)
        error65("stack I/O");
}
#else
#define STACK_PATH "/tmp/.pca.stk"
static u16 stackIno,stackCodeIno;
static void stackClose(void)
{
    if(stackIno)vol->unlink(STACK_PATH,0);
    stackIno=stackBytes=0;
}
#pragma code-name (push, "STACKCODE")
static void stackIO(u8 write,void *buf,u16 pos,u16 bytes)
{
    if(!stackIno){
        if(!write||vol->find(STACK_PATH))error65("parser scratch");
        stackIno=vol->create(STACK_PATH,0);
        if(!stackIno)error65("parser scratch");
    }
    if((write?vol->write(stackIno,pos,buf,bytes):
              vol->read(stackIno,pos,buf,bytes))!=bytes)
        error65("stack I/O");
}
#endif
static void stackSpill(void)
{
    if(stackBytes>65535u-CHUNK_BYTES)error65("parser scratch full");
    stackIO(1,states,stackBytes,STATE_BYTES);
    stackIO(1,vals,stackBytes+STATE_BYTES,VALUE_BYTES);
    stackBytes+=CHUNK_BYTES;
    memcpy(states,states+STACK_CHUNK,STATE_BYTES);
    memcpy(vals,vals+STACK_CHUNK,VALUE_BYTES);
}
static void stackFill(void)
{
    memcpy(states+STACK_CHUNK,states,STATE_BYTES);
    memcpy(vals+STACK_CHUNK,vals,VALUE_BYTES);
    stackBytes-=CHUNK_BYTES;
    stackIO(0,states,stackBytes,STATE_BYTES);
    stackIO(0,vals,stackBytes+STATE_BYTES,VALUE_BYTES);
}
#ifndef HOST
#pragma code-name (pop)
/* Swap in the rare spill code using the existing grammar cache buffer.
 * It never calls table() or the lexer while the page is resident. */
static void stackPage(u8 write)
{
    if(!stackCodeIno)stackCodeIno=vol->find("/lib/pcastack");
    if(!stackCodeIno||vol->read(stackCodeIno,0,GRAMBUF,512)!=512)
        error65("stack code");
    pccTags[0]=0;
    if(write)stackSpill();else stackFill();
}
#define stackSpill() stackPage(1)
#define stackFill() stackPage(0)
#endif
#endif
static PROC parse65()
{
    /* One parser per foreground X80 invocation. Static working
     * registers avoid repeated indexed accesses on cc65's C stack. */
    static int token,r,a,nt,state,rule;
    static u8 sp;
    static Index val,v;
#if !defined(HOST) && !defined(BIGTREE)
    static u8 watermark,definition,nextName;
    watermark=6;
#endif
    token=-1;sp=0;val=0;
    states[0]=0;vals[0]=0;cursor=src;used=6; /* reserve primitive type codes */
    for(;;){
        state=states[sp];
        state=YYSTATES+3*state;
        r=table(state);
        if(!r){
            if(token<0)token=lex(&val);
            if(state==YYSTATES+3&&!token){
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
            a=action(table(state+1),token);
            if(a>=0){v=val;token=-1;goto push;}
            r=action(table(state+2),token);
            if(r<=0){
#ifdef HOST
                fprintf(stderr,"offset %lu before %.42s ",(unsigned long)(cursor-src),cursor);
#else
                os->decimal(pageBase+(cursor-src));
#endif
                error65("syntax");
            }
        }
        rule=table(YYRULES+r);
#if (defined(SHORT_INPUT) && defined(BIGTREE)) || defined(HOST)
        if(stackBytes&&sp<(u8)rule+2){stackFill();sp+=STACK_CHUNK;}
#endif
        sp-=(u8)rule;
        v=reduce65(r,vals+sp+1);
#ifdef BIGTREE
        if(r==1)externalCount++;
#endif
#if !defined(HOST) && !defined(BIGTREE)
        if(r==1){
            definition=vals[sp+2];
            nextName=token==2;
            if(droppedProto&&!definition){
                droppedProto=0;used=watermark;
                if(nextName){if(used+1!=val)memcpy(&NODE(used+1),&NODE(val),sizeof(Node));val=++used;}
            }else if(NODE(definition).op!=8)watermark=used-nextName;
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
        nt=YYGOTOS+2*(rule>>8);a=action(table(nt),states[sp]);
        if(a<0)a=table(nt+1);
push:   if(++sp==STACKMAX){
#if (defined(SHORT_INPUT) && defined(BIGTREE)) || defined(HOST)
            stackSpill();sp-=STACK_CHUNK;
#elif defined(SHORT_INPUT)
            longjmp(errors,2);
#else
            error65("parser stack");
#endif
        }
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
    if(fread(big,2,YYWORDS,f)!=YYWORDS)return 2;
    fclose(f);f=fopen(argv[2],"rb");
    if(!f||fread(src,1,65535,f)>65534)return 2;
    fclose(f);
    if(setjmp(errors)){stackClose();return 1;}
    parse65();stackClose();if(wide)error65("wide types require native pccw");return generate65(src);
}
#else
int program(argc, argv)
int argc;
char **argv;
{
    if(argc!=3||memcmp((char*)PCC_STATE,"PCC!",4))return 1;
    switch(setjmp(errors)){
    case 0:break;
#ifndef BIGTREE
    case 2:
#if defined(SHORT_INPUT) && defined(BIGTREE)
        stackClose();
#endif
        /* Compact spills reuse the command marker. Restore it before
         * restarting the parser with 16-bit indices. */
#ifdef X80_SIG_ARENA
        sigClose();
#endif
        memcpy((char*)PCC_STATE,"PCC!",4);
        os->command="/lib/pca16";goto resume;
#endif
    default:
#if defined(SHORT_INPUT) && defined(BIGTREE)
        stackClose();
#endif
#ifdef X80_SIG_ARENA
        sigClose();
#endif
        freePages();return 1;
    }
#ifndef PCC_BRK32
    ino=vol->find("/lib/pca.tbl");
    if(!ino)error65("missing tables");
#endif
#ifdef BIGTREE
    STORE->count=STORE->treeStart;
    INFO->first=STORE->count;
    oldPage=255;
#endif
#ifdef SHORT_INPUT
    loadSource();
#else
    sourceBlock(0,src);sourceBlock(1,src+512);
#endif
#ifdef X80_SIG_ARENA
    memset(sigHead,0,64);
#endif
    IRMAGIC=0;parse65();
#if defined(SHORT_INPUT) && defined(BIGTREE)
    stackClose();
#endif
#ifndef BIGTREE
    if(wide&&used>155)longjmp(errors,2);
#endif
#ifdef X80_SIG_ARENA
    sigClose();
#endif
#ifdef BIGTREE
    syncOld();
    savePage((char*)TAIL,512);
    INFO->count=used;INFO->wide=wide;INFO->extra=extraPass;
    os->command=externalCount>256&&!wide&&!extraPass?"/lib/pcag16":"/lib/pcapack";
#else
    NODE(0).l=used;NODE(0).r=0;
    NODE(0).extra=wide;
    os->command=extraPass?"/lib/pcax":wide?"/lib/pcaw":"/lib/pca2";
resume:
#endif
    os->arguments[1]=' ';os->monitor->m->refresh=7;
    return 0;
}
#endif
