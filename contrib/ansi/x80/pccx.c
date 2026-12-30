/* Normalise automatic array initialisers and resolve function-local labels.
 * Runs only when the parser sees a brace initialiser or a named jump.
 * Never use a symbol from a different function's paged tree. */
#ifdef __PCC65__
#define FLATIR 1
#include "../pcc/tree.h"
#else
#include "../pcc65/tree.h"
#endif
#ifdef __PCC65__
/* Code modules stop before $a400. Reload the spelling cache after flow. */
#define inputText ((char*)PCC_SOURCE)
#else
static char inputText[1024];
#endif
static u8 used;
static u8 nbLabels,labels[64];
/* The native linker resolves module references at $a800. The module
 * receives the tree address in AX and returns an integer status in AX. */
#ifdef PCC_BRK32
extern int p32flow(char *);
extern int runinit(char *);
#else
typedef int (*Pass)();
static Pass flow;
static PROC loadFlow()
{
    Exec h;
    u16 ino=vol->find("/lib/pccflow"),base;
    if(!ino||vol->read(ino,0,&h,16)!=16||h.magic!=OMAGIC||
       h.flags!=0x1000||h.data||h.bss||h.reloc||h.syms||
       !h.codeSize||h.codeSize>7168||h.entry<(base=h.codeSize>6144?0xa400:0xa800)||
       h.entry>=base+h.codeSize||vol->size(ino)!=((u16)16)+h.codeSize||
       vol->read(ino,16,(char*)base,h.codeSize)!=h.codeSize)
        error65("invalid /lib/pccflow");
    flow=(Pass)h.entry;
}
#endif

static char *lexeme(id)
u8 id;
{
    u16 off=NODE(id).l+((u16)256)*NODE(id).r;
    sourceBlock(off>>9,inputText);
    sourceBlock((off>>9)+1,inputText+512);
    return inputText+(off&511);
}
static PROC identifier(id, dst)
u8 id;
char *dst;
{
    char *s=lexeme(id);
    u8 i=0;
    while(*s=='_'||isalnum(*s)){
        if(i==11)error65("label length");
        dst[i++]=*s++;
    }
    dst[i]=0;
}
static u8 label(name)
u8 name;
{
    char target[12],candidate[12];
    u8 i;
    identifier(name,target);
    for(i=0;i<nbLabels;i++){
        identifier(NODE(labels[i]).l,candidate);
        if(!strcmp(target,candidate))return i+1;
    }
    return 0;
}
static u8 make(op, left, right)
u8 op;
u8 left;
u8 right;
{
    Node *n;
    if(used==255)error65("initializer tree full");
    n=&NODE(++used);
    n->op=op;n->l=left;n->r=right;n->extra=0;
    return used;
}
/* Each declaration carries a constant row stride. Flatten direct double
 * subscripts before the existing one-dimensional address generator. */
static char matrices[96];
static u8 strides[8],matrixCount;
static u8 bound(id)
u8 id;
{
    u16 value;
    if(NODE(id).op!=165)error65("constant dimension");
    value=strtoul(lexeme(id),0,0);
    if(!value||value>64)error65("dimension");
    return value;
}
static u8 stride(id)
u8 id;
{
    char name[12];
    u8 i;
    if(NODE(id).op!=164)return 0;
    identifier(id,name);
    for(i=0;i<matrixCount;i++)if(!strcmp(name,matrices+12*i))return strides[i];
    return 0;
}
static PROC matricesOf(top)
u8 top;
{
    u8 i,j;
    for(i=7;i&&i<=top;i++){
        Node *n=&NODE(i);
        Node *left=&NODE(n->l);
        if(n->op==59&&left->op==59){
            u16 count;
            u8 cols=bound(n->r);
            if(NODE(left->l).op!=164||matrixCount==8||stride(left->l))
                error65("matrix declaration");
            count=(u16)cols*bound(left->r);
            if(count>64)error65("matrix size");
            identifier(left->l,matrices+12*matrixCount);
            strides[matrixCount++]=cols;
            n->l=left->l;n->r=make(180,count,0);
        }
    }
    if(!matrixCount)return;
    for(i=7;i&&i<=top;i++){
        Node *n=&NODE(i);
        Node *left=&NODE(n->l);
        if(n->op==160&&left->op==160&&(j=stride(left->l))!=0){
            u8 offset=make(132,left->r,make(180,j,0));
            n->l=left->l;
            n->r=make(129,offset,n->r);n->extra=1;
            left->op=0;
        }
    }
    for(i=7;i&&i<=top;i++)
        if(NODE(i).op==160&&stride(NODE(i).l)&&!NODE(i).extra)
            error65("matrix needs two subscripts");
}
static u8 unit()
{
    u8 i,index;
    int result;
    used=NODE(0).l;matrixCount=0;
    matricesOf(used);
    nbLabels=0;
    memset((char*)PCC_WORK,0,768);
    for(i=7;i&&i<=used;i++){
        Node *n=&NODE(i);
        if(n->op!=106&&n->op!=111)continue;
        index=label(n->l);
        if(!index){
            if(nbLabels==64)error65("excess labels");
            labels[nbLabels++]=i;
            index=nbLabels;
        }
        ((u8*)(PCC_WORK+0x100u))[i]=index;
    }
#ifdef PCC_BRK32
    result=p32flow((char*)IR);
#else
    loadFlow();
    result=flow(IR);
#endif
    if(result==1)error65("duplicate or excess label");
    if(result==2)error65("undefined label");
    if(result==3)error65("goto crosses local frame");
    if(result)error65("flow failure");
    /* Resolve explicit bounds while source pages are accessible. */
    NODE(0).l=used;
    result=0;
    for(i=7;i&&i<=used;i++)if(NODE(i).op==80){
        Node *decl=&NODE(NODE(i).l);
        if(decl->op==59)NODE(i).extra=bound(decl->r);
        else if(decl->op!=56||!decl->extra)error65("array initializer");
        result=1;
    }
    memset((char*)PCC_WORK,0,768);
    return result;
}
static PROC writeTree(page)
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
/* Keep the continuation outside the code and tree windows. */
#define CTRL ((u16*)(PCC_STATE+0x4c0u))
#define RESUME ((char*)(PCC_STATE+0x4d0u))
int program(argc, argv)
int argc;
char **argv;
{
    u8 page=STORE->treeStart,wide=NODE(0).extra;
    u8 multi=page!=STORE->count;
    if(argc!=3||IRMAGIC!=153)return 1;
    if(setjmp(errors)){freePages();return 1;}
    if(CTRL[0]==16501){
        CTRL[0]=0;
        page=CTRL[3];wide=CTRL[4];
        switch(CTRL[1]){
        case 0:break;
        case 1:error65("initializer tree full");
        case 2:error65("initializer size");
        case 3:error65("array bound");
        case 4:error65("excess initializer");
        default:error65("initializer element type");
        }
        if(!multi)goto finish;
        writeTree(page);
        page+=2;
    }
    while(!multi||page<STORE->count){
        if(multi){
            sourceBlock(page,(char*)IR);
            sourceBlock(page+1,(char*)IR+512);
        }
        if(unit()){
#ifdef PCC_BRK32
            switch(runinit((char*)IR)){
            case 0:break;
            case 1:error65("initializer tree full");
            case 2:error65("initializer size");
            case 3:error65("array bound");
            case 4:error65("excess initializer");
            default:error65("initializer element type");
            }
#else
            CTRL[0]=16501;CTRL[1]=255;
            CTRL[2]=(u16)&os->monitor->m->refresh;
            CTRL[3]=page;CTRL[4]=wide;
            strcpy(RESUME,"/lib/pcax");
            os->arguments[1]=' ';
            os->command="/lib/pccinit";
            os->monitor->m->refresh=7;
            return 0;
#endif
        }
        if(!multi)break;
        writeTree(page);
        page+=2;
    }
finish:
    os->arguments[1]=' ';os->command=wide?"/lib/pcaw":"/lib/pca2";
    os->monitor->m->refresh=7;
    return 0;
}
