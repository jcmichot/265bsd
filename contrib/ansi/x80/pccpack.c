/* Translate the paged LR graph into the compact postorder representation
 * shared by the existing code generator and native transformation passes.
 * Keep global names and frame bindings at stable offsets in every window. */
#define PASS_ONE
#ifdef __PCC65__
#define FLATIR 1
#include "../pcc/tree.h"
#include "../pcc/large.h"
#else
#include "../pcc65/tree.h"
#include "../pcc65/large.h"
#endif

/* Input pages and output windows must never alias. */
#ifdef __PCC65__
/* Two 512-byte pages, each with 64 eight-byte records. */
#define cache ((char*)PCC_WORK)
#define CACHE_AT(slot) ((Large*)(cache+512*(slot)))
#else
static Large cache[128];
#define CACHE_AT(slot) (cache+64*(slot))
#endif
static u8 treeTags[2];
static Large *get(id)
u16 id;
{
    u8 p,s;
    if(id<7||id>INFO->count)error65("bad tree reference");
    p=INFO->first+(id>>6);
    s=p&1;
    if(treeTags[s]!=p){
        sourceBlock(p,(char*)CACHE_AT(s));
        treeTags[s]=p;
    }
    return CACHE_AT(s)+(id&63);
}

static u16 keys[256],pending[256];
#ifdef __PCC65__
/* The upper third of the 1536-byte scratch area survives tree misses.
 * Label resolution runs only on fallback, after the last compact window. */
#define top ((u16*)(PCC_WORK+0x400u))
#define statements ((u16*)PCC_STATE)
#elif defined(PCC_BRK32)
static u16 top[256],statements[1024];
#else
#include "fastalloc.h"
#define PACK_ARENA
static u16 *top,*statements;
static void pushWord(u16 value)
{
    u16 *word=fastalloc(sizeof(u16));
    if(!word)longjmp(errors,2);
    *word=value;
}
#endif
/* Cache direct hits. On collision the compact table is authoritative,
 * including after rolling back an overfull statement. */
static u8 phase[256],recent[128];
static u16 used,omit;
static u8 findId(id)
u16 id;
{
    u16 i;
    if(id<7)return id;
    i=recent[id&127];
    if(!i)return 0;
    if(i<=used&&keys[i]==id)return i;
    for(i=used;i>6;i--)if(keys[i]==id)return i;
    return 0;
}

/* Values of extra are normally operators, not references. */
static u8 third(op)
u8 op;
{
    switch(op){
    case 6:case 8:case 15:case 17:case 40:case 43:case 46:
    case 56:case 97:case 100:case 147:case 158:case 159:return 1;
    }
    return 0;
}

static u8 add(op,l,r,x,id)
u8 op;
u8 l;
u8 r;
u8 x;
u16 id;
{
    Node *n;
    if(used==255)longjmp(errors,2);
    keys[++used]=id;
    if(id)recent[id&127]=used;
    n=&NODE(used);
    n->op=op;n->l=l;n->r=r;n->extra=x;
    return used;
}

/* Explicit traversal stack: never recurse on the 65C02 page-one stack.
 * Return zero on overflow; the caller can retry at a statement boundary. */
static u8 copyTree(root)
u16 root;
{
    Large *n;
    u16 depth=0,id,child;
    u8 op,l,r,x;
    if(!root)return 0;
    pending[0]=root;phase[0]=0;
    for(;;){
        id=pending[depth];
        if(!findId(id)){
            n=get(id);op=n->op;
            if(op!=164&&op!=165&&op!=167){
                if(phase[depth]<3){
                    switch(phase[depth]++){
                    case 0:child=n->l;break;
                    case 1:child=id==omit?0:n->r;break;
                    default:child=third(op)&&(n->extra>7||op==97||op==100||op==147)?n->extra:0;
                    }
                    if(child>6&&!findId(child)){
                        if(depth==255)return 0;
                        pending[++depth]=child;phase[depth]=0;
                    }
                    continue;
                }
                l=findId(n->l);r=id==omit?0:findId(n->r);
                x=third(op)&&(n->extra>7||op==97||op==100||op==147)?findId(n->extra):n->extra;
            }else{
                l=n->l;r=n->r;x=n->extra;
            }
            if(used==255)return 0;
            add(op,l,r,x,id);
        }
        if(!depth)return findId(root);
        depth--;
    }
}

static PROC flushTree(root)
u8 root;
{
    /* A compact tree takes two pages. If the remaining spool cannot
     * hold both, discard the compact prefix and use the original IR.
     * Reserve the last short page of the V7 file for source text. */
    if(STORE->count>253 ||
       (STORE->count>=STORE->ram && STORE->count-STORE->ram>125))
        longjmp(errors,2);
    NODE(0).op=root;NODE(0).l=used;
    savePage((char*)IR,512);
    savePage((char*)IR+512,512);
}

/* Split the outermost list only. A loop or conditional stays indivisible. */
static PROC split(fn)
u16 fn;
{
    u16 block=get(fn)->r,list,n=0,base,mark;
    u8 prologue,frame,seq=0,item,first=1;
    /* Leave room for typed operations and local initializer stores. */
    u8 limit=INFO->wide?155:INFO->extra?195:253;
    if(get(block)->op==9)block=get(block)->r;
    if(get(block)->op!=92)longjmp(errors,2);
    list=get(block)->r;
#ifdef PACK_ARENA
    statements=(u16*)fastmark();
#endif
    while(list){
#ifndef PACK_ARENA
        if(n==1024)longjmp(errors,2);
#endif
#ifdef __PCC65__
        n++;
        if(get(list)->op!=12)break;
#elif defined(PACK_ARENA)
        ++n;
        if(get(list)->op!=12){pushWord(list);break;}
        pushWord(get(list)->r);
#else
        if(get(list)->op!=12){statements[n++]=list;break;}
        statements[n++]=get(list)->r;
#endif
        list=get(list)->l;
    }
    omit=block;
    prologue=copyTree(fn);
    omit=0;
    if(!prologue||used>250)longjmp(errors,2);
    frame=findId(block);
    /* The native flow and initializer passes still see ordinary C nodes.
     * Reserve fields of the sentinel records for the two open scopes. */
    NODE(0).r=prologue;
    NODE(1).r=frame;
    base=used;
    while(n){
        mark=used;
#ifdef __PCC65__
        /* Walk the immutable, paged list instead of retaining 2 KiB
         * across calls. Only oversized function bodies use this path. */
        list=get(block)->r;
        item=0;
        {
            u16 steps=n;
            while(--steps)list=get(list)->l;
        }
        if(get(list)->op==12)list=get(list)->r;
        item=copyTree(list);
#else
        item=copyTree(statements[n-1]);
#endif
        if(!item||used>limit){
            used=mark;
            if(!seq&&!first)longjmp(errors,2);
            if(first){
                NODE(frame).r=seq;
                flushTree(prologue);
                NODE(0).r=0;
                first=0;
            }else flushTree(add(184,seq,0,0,0));
            used=base;seq=0;
        }else{
            seq=seq?add(12,seq,item,0,0):item;
            n--;
        }
    }
    if(first){
        NODE(0).r=0;
        NODE(frame).r=seq;
        flushTree(prologue);
    }else flushTree(add(184,seq,1,0,0));
#ifdef PACK_ARENA
    fastrelease((u16)statements);
#endif
}

/* A compact window may end before a forward goto. Resolve labels directly
 * on the paged graph, reusing the discarded packer's work arrays. */
#ifdef PACK_ARENA
typedef struct {char name[12];u16 def,scope;} Label;
typedef struct {u16 id,scope;} PendingStmt;
static Label *labels;
static u16 labelCount,stackSize;
/* Label records grow upward with fastalloc, traversal frames grow
 * downward. No predetermined label count or nesting limit. */
static PendingStmt *stackAt(u16 depth)
{
    return (PendingStmt*)0xc000u-depth;
}
#else
#define LABELS ((char*)statements)
#define DEF (statements+384)
#define SCOPE (statements+448)
static u8 labelCount;
static u16 stackSize;
#endif
static PROC queueStmt(id, scope)
u16 id;
u16 scope;
{
    if(!id)return;
#ifdef PACK_ARENA
    {
        PendingStmt *entry=stackAt(stackSize+1);
        if((u16)entry<fastmark())error65("statement workspace");
        entry->id=id;entry->scope=scope;stackSize++;
    }
#else
    if(stackSize==256)error65("statement nesting");
    pending[stackSize]=id;
    keys[stackSize++]=scope;
#endif
}
#ifdef PACK_ARENA
static u16 namedLabel(leaf)
#else
static u8 namedLabel(leaf)
#endif
u16 leaf;
{
    Large *n=get(leaf);
    u16 at=n->l+256*n->r;
    char *buf=(char*)PCC_WORK;
    char name[12];
    u16 i=0;
#ifdef __PCC65__
    /* The spelling buffer borrows both tree frames. */
    treeTags[0]=255;treeTags[1]=255;
#endif
    sourceBlock(at>>9,buf);
    if((at&511)>500)sourceBlock((at>>9)+1,buf+512);
    buf+=at&511;
    while(i<11&&(isalnum(*buf)||*buf=='_'))name[i++]=*buf++;
    name[i]=0;
#ifdef PACK_ARENA
    for(i=0;i<labelCount;i++)if(!strcmp(name,labels[i].name))return i;
    if(fastmark()+sizeof(Label)>(u16)stackAt(stackSize))error65("label workspace");
    {
        Label *entry=fastalloc(sizeof(Label));
        if(!entry)error65("label workspace");
        strcpy(entry->name,name);entry->def=entry->scope=0;
    }
#else
    for(i=0;i<labelCount;i++)if(!strcmp(name,LABELS+12*i))return i;
    if(i==64)error65("excess labels");
    strcpy(LABELS+12*i,name);
#endif
    labelCount++;return i;
}
/* The label patch belongs to the same input page as the goto. */
static PROC writeLabel(id)
u16 id;
{
    u8 page;
    page=INFO->first+(id>>6);
    if(page<STORE->ram)
        os->aux(2,PHYSICAL(page),ADDRESS(page),CACHE_AT(page&1));
    else if(vol->write(STORE->ino,(page-STORE->ram)*((u16)512),CACHE_AT(page&1),512)!=512)
        error65("goto write");
}
static PROC resolveBody(root,pass)
u16 root;
u8 pass;
{
    u16 id,scope;
    u16 index;
    Large n;
    queueStmt(root,0);
    while(stackSize){
#ifdef PACK_ARENA
        id=stackAt(stackSize)->id;scope=stackAt(stackSize)->scope;stackSize--;
#else
        id=pending[--stackSize];scope=keys[stackSize];
#endif
        memcpy(&n,get(id),sizeof(Large));
        switch(n.op){
        case 92:queueStmt(n.r,n.l?id:scope);break;
        case 99:queueStmt(n.l,scope);break;
        case 12:case 110:
            queueStmt(n.l,scope);queueStmt(n.r,scope);break;
        case 9:case 96:case 98:case 101:queueStmt(n.r,scope);break;
        case 97:queueStmt(n.r,scope);
        case 100:queueStmt(n.extra,scope);break;
        case 111:
            if(pass)break;
            index=namedLabel(n.l);
#ifdef PACK_ARENA
            if(labels[index].def)error65("duplicate label");
            labels[index].def=id;labels[index].scope=scope;break;
#else
            if(DEF[index])error65("duplicate label");
            DEF[index]=id;SCOPE[index]=scope;break;
#endif
        case 106:
            if(!pass)break;
            index=namedLabel(n.l);
#ifdef PACK_ARENA
            if(!labels[index].def)error65("undefined label");
            if(scope!=labels[index].scope)error65("goto crosses local frame");
            get(id)->l=labels[index].def;
#else
            if(!DEF[index])error65("undefined label");
            if(scope!=SCOPE[index])error65("goto crosses local frame");
            get(id)->l=DEF[index];
#endif
            writeLabel(id);
            break;
        }
    }
}
static PROC fixLabels()
{
    u16 id=INFO->root,unit,body;
    while(id){
        unit=id;
        if(get(id)->op==1){unit=get(id)->r;id=get(id)->l;}
        else id=0;
        if(!unit||get(unit)->op!=8)continue;
        body=get(unit)->r;
        labelCount=0;
#ifdef PACK_ARENA
        fastinit();labels=(Label*)fastmark();
#else
        memset(DEF,0,128);
#endif
        resolveBody(body,0);resolveBody(body,1);
    }
}

int program(argc,argv)
int argc;
char **argv;
{
    u16 id,n=0,base;
    u8 unit,globals=0;
    if(argc!=3||!INFO->root)return 1;
#ifdef PACK_ARENA
    fastinit();
#endif
    switch(setjmp(errors)){
    case 0:break;
    case 2:
        /* Throw away partially packed output, retaining the original
         * source and the complete 16-bit graph. */
        STORE->count=STORE->treeStart;
        if(INFO->extra&2){
            fixLabels();
        }
        os->arguments[1]=' ';
        os->command="/lib/pcag16";
        os->monitor->m->refresh=7;
        return 0;
    default:freePages();return 1;
    }
    STORE->treeStart=STORE->count;
    /* Never split a jump from its destination across compact windows. */
    if(INFO->extra==2)longjmp(errors,2);
    used=6;NODE(0).r=0;
    id=INFO->root;
#ifdef PACK_ARENA
    top=(u16*)fastmark();
#endif
    while(id){
#ifdef PACK_ARENA
        ++n;
        if(get(id)->op!=1){pushWord(id);break;}
        pushWord(get(id)->r);
#else
        if(n==256)longjmp(errors,2);
        if(get(id)->op!=1){top[n++]=id;break;}
        top[n++]=get(id)->r;
#endif
        id=get(id)->l;
    }
    while(n){
        id=top[--n];
        if(!id)continue;
        /* Keep definitions in order, but do not replicate the entire
         * declaration list in every subsequent function. */
        if(get(id)->op==8){
            if(globals){flushTree(globals);globals=0;used=6;}
            unit=copyTree(id);
            if(!unit||(INFO->wide&&used>155)){used=6;split(id);}
            else flushTree(unit);
            used=6;
            continue;
        }
        base=used;
        unit=copyTree(id);
        if(globals&&(!unit||used>(INFO->wide?128:192))){
            used=base;flushTree(globals);
            globals=0;used=6;
            unit=copyTree(id);
        }
        if(!unit)longjmp(errors,2);
        globals=globals?add(1,globals,unit,0,0):unit;
    }
    if(globals)flushTree(globals);
    IRMAGIC=153;NODE(0).extra=INFO->wide;
    os->arguments[1]=' ';
    os->command=INFO->extra?"/lib/pcax":INFO->wide?"/lib/pcaw":"/lib/pca2";
    os->monitor->m->refresh=7;
    return 0;
}
