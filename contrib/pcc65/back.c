/* BSD65 second pass. Integer argument and result in A (lo), X (hi).
 * Preserve the parameter on the processor stack across nested calls. */
#ifdef __PCC65__
#define FLATIR 1
#endif
#include "tree.h"
#ifdef GEN16
#include "large.h"
typedef u16 Ref;
#undef NODE
#define NODE(i) (*largeAt(i))
/* Take a snapshot before a recursive lookup can replace OLD. The
 * bootstrap compiler does not implement aggregate assignment yet. */
#ifdef __PCC65__
#define COPY_NODE(i) memcpy(n,largeAt(i),8)
#else
#define COPY_NODE(i) copy=NODE(i)
#endif
#else
typedef u8 Ref;
#endif
#ifdef HOST
#undef src
static char *sourceText;
#define src sourceText
static char outputText[65536];
#else
/* Keep one page of lookahead, and copy identifiers before another
 * lookup. The entire native code window is then available for pass 2. */
static u8 tokTag;
static char *token65(at)
u16 at;
{
    u8 page=at>>9;
    char *buf=(char*)0xa00;
    if(tokTag!=page+1){
        sourceBlock(page,buf);sourceBlock(page+1,buf+512);
        tokTag=page+1;
    }
    return buf+(at&511);
}
#undef TOK
#define TOK(i) token65(NODE(i).l+((u16)256)*NODE(i).r)
#define outputText ((char*)0xe00)
static u16 saved;
static char *dest;
#ifdef __PCC65__
static char asmPath[]={'/','t','m','p','/','.','p','c','c','.','s',0};
#endif
static PROC flush65(n)
u16 n;
{
    if(!saved){
        if(vol->find(dest))error65("output exists");
        saved=os->save(dest,outputText,n,0);
        if(!saved)error65("create");
    }else if(vol->write(saved,vol->size(saved),outputText,n)!=n)error65("write");
}
#endif
#ifdef HOST
static u16 length65;
#else
/* The V7 inode holds the 32-bit file offset. Only the cursor inside
 * the output page is resident. Overflow of the byte flushes the page. */
static u8 length65;
#endif
#ifdef GEN16
#define labelBase 0
#else
static u16 labelBase;
#endif
static u8 temps,depth65,frame;
static PROC emit65(s)
char *s;
{
    u16 n=strlen(s);
#ifdef HOST
    if(length65>(u16)~n)error65("asm full");
    strcpy(outputText+length65,s);length65+=n;
#else
    while(n--){
        outputText[length65]=*s++;
        length65++;
        if(!(length65))flush65(256);
    }
#endif
}
static PROC number65(n)
u16 n;
{
    char buf[7];
#ifdef HOST
    sprintf(buf,"%u",(unsigned)n);
#else
    utoa(n,buf,10);
#endif
    emit65(buf);
}
static PROC id65(id)
Ref id;
{
    char *s=TOK(id),*p=s,c;
    while(isalnum(*p)||*p=='_')p++;
    c=*p;*p=0;emit65("_");emit65(s);*p=c;
}
static PROC literal65(n)
u16 n;
{
    emit65("lda #");number65(n&255);emit65("\nldx #");number65(n>>8);emit65("\n");
}
static PROC ret65()
{
    u8 i=frame;while(i--)emit65("ply\n");
    emit65("rts\n");
}
static PROC string65(id)
Ref id;
{
    char *p=TOK(id)+1;
    emit65("lda #<.s");number65(labelBase+id);emit65("\nldx #>.s");number65(labelBase+id);
    emit65("\njmp .e");number65(labelBase+id);emit65("\n.s");number65(labelBase+id);emit65(":\n");
    while(*p!='"'){
        u8 c=*p++;
        if(c=='\\'){c=*p++;if(c=='n')c=10;else if(c=='t')c=9;}
        emit65(".byte ");number65(c);emit65("\n");
    }
    emit65(".byte 0\n.e");number65(labelBase+id);emit65(":\n");
}
static PROC label65(prefix, id, suffix)
char *prefix;
Ref id;
char *suffix;
{
    emit65(prefix);number65(labelBase+id);emit65(suffix);
}
/* Stack layout, low byte first: locals, saved first argument, return PC,
 * remaining arguments. temps tracks transient pushes during evaluation. */
/* Each symbol page holds 64 bindings, 64 source offsets and 64 chain
 * links. A chain contains one-based indices. No page pointer is kept
 * over a lookup. Tags and members have separate namespaces. */
typedef struct {u8 pos,kind;u16 size;} Binding;
#ifdef GEN16
#define symbols ((u16*)0x7100)
#else
static u16 symbols[40];
#endif
static Ref loopId;
static u16 nv,ng;
static u8 argc65,loopFrame;
static u16 position(id)
Ref id;
{
    return NODE(id).l+((u16)256)*NODE(id).r;
}
static u8 equalAt(at,id)
u16 at;
Ref id;
{
    char copy[13],*p=copy,*q;
#ifdef HOST
    memcpy(copy,src+at,12);
#else
    memcpy(copy,token65(at),12);
#endif
    copy[12]=0;q=TOK(id);
    while(isalnum(*p)||*p=='_')if(*p++!=*q++)return 0;
    return !isalnum(*q)&&*q!='_';
}
#define sameName(a,b) equalAt(symbols[a],b)
#define SYMLIMIT 1024
/* Guest bootstrap overlays are capped at 11200 bytes. Reserve the
 * last KiB above them for the hash buckets and page cache. */
#ifdef __PCC65__
#define heads ((u16*)0xbc00)
#else
static u16 heads[128];
#endif
static u8 bucket;
#ifdef HOST
static u16 allNames[4096];
#define CACHE (allNames+((nvPage)*256))
#else
#ifdef __PCC65__
#define CACHE ((u16*)0xbe00)
#else
static u16 cache65[256];
#define CACHE cache65
#endif
#define SYMFILE "/.pcc.sym"
static u16 symInode;
static u8 modified,allocated;
static PROC closeNames()
{
    if(symInode)vol->unlink(SYMFILE,0);
    symInode=0;
}
/* STORE is frozen during code generation. Its first unused page is
 * the start of our RAM prefix. Only evicted pages require storage. */
static PROC nameIO(op,p)
u8 op,p;
{
    u16 offset;
    if(STORE->count<STORE->ram){
        u8 available=STORE->ram-STORE->count;
        if(p<available){
            p+=STORE->count;
            os->aux(op,PHYSICAL(p),ADDRESS(p),CACHE);
            return;
        }
        p-=available;
    }
    if(!symInode){
        if(op==1||vol->find(SYMFILE))error65("symbol scratch busy");
        symInode=vol->create(SYMFILE,0);
        if(!symInode)error65("symbol scratch");
    }
    offset=(u16)p<<9;
    if((op==1?vol->read(symInode,offset,CACHE,512):
        vol->write(symInode,offset,CACHE,512))!=512)error65("symbol I/O");
}
#endif
static u8 nvPage;
#define OFFSETS (CACHE+128)
#define LINKS (CACHE+192)
#define VAR(i) (((Binding*)CACHE)+((i)&63))
static PROC selectName(index)
u16 index;
{
    u8 p=index>>6;
#ifndef HOST
    if(p==nvPage)return;
    if(modified)nameIO(2,nvPage);
    if(p<allocated)nameIO(1,p);
    else allocated=p+1;
    modified=0;
#endif
    nvPage=p;
}
static u8 nameHash(p)
char *p;
{
    u8 h=0;
    while(isalnum(*p)||*p=='_')h=h*13+*p++;
    return h&127;
}
static Binding *lookup(id)
Ref id;
{
    u16 i;
    bucket=nameHash(TOK(id));
    i=heads[bucket];
    while(i){
        --i;
        selectName(i);
        if(equalAt(OFFSETS[i&63],id))return VAR(i);
        i=LINKS[i&63];
    }
    return 0;
}
static Binding *addName(id)
Ref id;
{
    u8 i=nv&63;
    if(nv==SYMLIMIT)error65("names full");
    selectName(nv);
    OFFSETS[i]=position(id);
    LINKS[i]=heads[bucket];
    heads[bucket]=++nv;
#ifndef HOST
    modified=1;
#endif
    return VAR(i);
}
/* Reverse insertion order restores the previous bucket heads,
 * including locals hidden by the end of a nested block. */
static PROC trimNames(limit)
u16 limit;
{
    u8 i;
    while(nv>limit){
        --nv;
        selectName(nv);
        i=nv&63;
#ifdef HOST
        heads[nameHash(src+OFFSETS[i])]=LINKS[i];
#else
        heads[nameHash(token65(OFFSETS[i]))]=LINKS[i];
#endif
    }
}
/* kinds: 1 char, 2 int, 3/4 pointer, 5/6 array */
static u16 constant(id)
Ref id;
{
    char *p;
    if(NODE(id).op==180)return NODE(id).l+((u16)256)*NODE(id).r;
#ifdef GEN16
    if(NODE(id).op==154)return -constant(NODE(id).l);
    if(NODE(id).extra)error65("wide literal");
#endif
    if(NODE(id).op!=165)error65("constant");
    p=TOK(id);
    if(*p!=39)return wordValue(p);
    if(p[1]!=92)return p[1];
    switch(p[2]){
    case 'n':return 10;
    case 'r':return 13;
    case 't':return 9;
    case '0':return 0;
    default:return p[2];
    }
}
/* Packed Apple structures. A record type is 8..15, a pointer to it
 * 16..23. Field offsets are scoped by the tag, not by the member name. */
#ifdef GEN16
/* The compact tree area is free until the page buffer at $7300. */
#define MAXFIELDS 64
#define fields ((Binding*)0x7200)
#else
#define MAXFIELDS 32
#ifdef HOST
static Binding fields[32];
#else
#define fields ((Binding*)0xf80)
#endif
#endif
#define TAGBASE (MAXFIELDS)
/* No initial contents required. IR ends at $7501 and STORE starts at $75b0. */
#ifdef __CC65__
#pragma bss-name(push,"PCCWORK")
#endif
static u8 unions[8],owner[MAXFIELDS];
static Ref tag[8];
#ifndef GEN16
static u8 descriptor[32];
#endif
#ifdef __CC65__
#pragma bss-name(pop)
#endif
static u8 nf,ns,bitpos,width[8];
static PROC bind65();
static PROC layout(id, rec)
Ref id;
u8 rec;
{
#ifdef GEN16
    Large copy;
    Large *n=&copy;
#else
    Node *n=&NODE(id);
#endif
#ifdef GEN16
    COPY_NODE(id);
#endif
    if(n->op==45){layout(n->l,rec);layout(n->r,rec);return;}
    if(n->op!=46)error65("field type");
    bind65(n->l,n->extra,rec);
}
static u8 recordType(id)
Ref id;
{
    u8 i,anon;
    Ref name;
    if(id<=7)return id;
    if(NODE(id).op==56){
        u8 base=recordType(NODE(id).extra);
        if(base==1||base==2)return base+2;
        if(base>=8&&base<16)return base+8;
        error65("ptr alias");
    }
    name=NODE(id).l;
    anon=NODE(name).op==42;
    for(i=0;i<ns;i++){
        if(anon?tag[i]==name:!tag[i]&&sameName(TAGBASE+i,name))return i+8;
    }
    if(ns==8||NODE(id).op!=40)error65("struct tag");
    symbols[TAGBASE+ns]=position(name);
    unions[ns]=NODE(id).extra;tag[ns++]=anon?name:0;
    bitpos=0;layout(NODE(id).r,i+8);
    return i+8;
}
static Binding *member();
/* A V7 brace list is left associative. Emit each word in source
 * order. The caller pads partially initialised objects with zeroes. */
static PROC dataValues(id, size)
Ref id;
u8 size;
{
#ifdef GEN16
    if(NODE(id).op==82)error65("bad list");
#else
    Node *n=&NODE(id);
    if(n->op==82){
        dataValues(n->l,size);id=n->r;
    }
#endif
    emit65(size==1?".byte ":".word ");
    number65(constant(id));emit65("\n");
}
static PROC bind65(id, type, mode)
Ref id;
Ref type;
u8 mode;
{
#ifdef GEN16
    Large copy;
    Large *n=&copy;
#else
    Node *n=&NODE(id);
#endif
    u8 op;
    u16 bytes=2;
#ifdef GEN16
    u16 head=0,count=0,first;
#endif
    Binding *b;
    if(!id)return;
#ifdef GEN16
    COPY_NODE(id);
#endif
    op=n->op;
    if(op==71||op==50||op==74||op==10){
        bind65(n->l,type,mode);bind65(n->r,type,mode);return;
    }
    if(op==17){bind65(n->l,n->extra,1);return;}
    if(op==15||op==185){
        bind65(n->l,0,2);bind65(n->r,n->extra,op==185?4:2);return;
    }
#ifndef GEN16
    if(op==53){
        /* Adjacent fields share a word, even across declarations. */
        if(mode<8||nf==MAXFIELDS||type==1)error65("bit-field");
        bytes=constant(n->r);
        if(!bytes||bytes>16)error65("bit width");
        mode-=8;
        if(unions[mode]||bitpos+bytes>16)bitpos=0;
        if(!bitpos){
            if(unions[mode]){if(width[mode]<2)width[mode]=2;}
            else if(width[mode]>253)error65("record size");
            else width[mode]+=2;
        }
        symbols[nf]=position(n->l);
        b=fields+nf;owner[nf]=mode+8;
        b->kind=32+nf;b->size=2;
        b->pos=unions[mode]?0:width[mode]-2;
        descriptor[nf++]=(bitpos<<4)|(bytes-1);
        bitpos+=bytes;return;
    }
    if(mode>=8)bitpos=0;
#else
    if(op==53)error65("bitfield");
#endif
#ifdef GEN16
    if(type>=3&&type<=6&&op!=56)error65("wide type");
#endif
    if(op==79||op==80)id=n->l;
    if(!id)return;
    type=recordType(type);
#ifdef GEN16
    /* Reverse the list links via the spare word, never use recursion
     * proportional to the number of constants. */
    if(op==80){
        if(mode!=3)error65("local list");
        first=n->r;
        while(NODE(first).op==82){
            setExtra(first,head);head=first;
            first=NODE(first).l;count++;
        }
        count++;
        if(NODE(id).op==56&&NODE(id).extra){
            bytes=count*type;type+=4;id=NODE(id).l;
        }
    }
#endif
    while(NODE(id).op==56){type=type>=8?type+8:type==1?3:4;id=NODE(id).l;}
    if(NODE(id).op==59){
        if(type==7)type=2;
        if(type>2||!mode||(NODE(NODE(id).r).op!=165&&NODE(NODE(id).r).op!=180))error65("array size");
        bytes=constant(NODE(id).r);
        if(!bytes||bytes>(mode==3?(type==1?32767:16383):64))error65("array size");
        bytes*=type;type+=4;id=NODE(id).l;
    }
    if(!id)return;
    if(NODE(id).op!=164)error65("declarator");
    if(mode>=8){
        if(nf==MAXFIELDS)error65("fields");
        if(type==1)bytes=1;
        symbols[nf]=position(id);
        b=fields+nf;owner[nf++]=mode;
        b->kind=type;b->pos=width[mode-8];b->size=bytes;
        if(unions[mode-8]){
            b->pos=0;
            if(bytes>width[mode-8])width[mode-8]=bytes;
            return;
        }
        if(bytes+b->pos>255)error65("struct size");
        width[mode-8]+=bytes;return;
    }
    if(type>=8&&type<16){
        if(mode==1||op==79)error65("record value");
        bytes=width[type-8];
    }
    b=lookup(id);
    if(mode==1){
        if(!b)error65("bad param");
#ifndef HOST
        modified=1;
#endif
        b->kind=type;return;
    }
    if(b)error65("duplicate");
    b=addName(id);b->kind=type;b->size=type==1?1:bytes;
    if(mode==4){
        /* Static storage is part of the loaded image. Jump over the data
         * on every entry, including recursive calls. Use the declaration
         * offset as a private label, so identical names stay independent. */
        b->pos=255;
        label65("jmp .j",id,"\n.v");number65(position(id));emit65(":\n");
        if(op==79)dataValues(n->r,type);
        else{emit65(".space ");number65(b->size);emit65("\n");}
        label65(".j",id,":\n");return;
    }
    if(mode==3){
        b->pos=0;ng=nv;
        emit65(".globl ");id65(id);emit65("\n");id65(id);emit65(":\n");
        if(op==79){dataValues(n->r,type);return;}
        if(op==80){
#ifdef GEN16
            if(type<5||type>6||count>bytes/(type-4))error65("array bound");
            dataValues(first,type-4);
            while(head){
                dataValues(NODE(head).r,type-4);
                head=NODE(head).extra;
            }
            bytes-=count*(type-4);
#else
            dataValues(n->r,type-4);
            bytes-=n->extra*(type-4);
#endif
            if(!bytes)return;
        }
        emit65(".space ");number65(type==1?1:bytes);
        emit65("\n");return;
    }
    if(!mode){
        /* AX is pushed after binding the arguments. */
        b->pos=126+(argc65?2*argc65+3:1);
        argc65+=NODE(id).extra?NODE(id).extra:1;return;
    }
    if(frame+bytes>80)error65("frame");
    /* Store a biased offset from entry SP. Leaving a nested block
     * only changes frame, never the positions of outer variables.
     * Zero remains reserved for a global binding. */
    frame+=bytes;
    b->pos=129-frame;
    while(bytes--)emit65("pha\n");
}
/* In a subtraction both arrays and pointers denote addresses. */
static u8 isAddress(t)
u8 t;
{
    return (t>=3&&t<=6)||(t>=16&&t<32);
}
static u8 kind(id)
Ref id;
{
    Binding *b;
    if(NODE(id).op==163){
        b=member(id);
        return b->kind>=32?7:b->kind;
    }
    if(NODE(id).op==167)return 3;
    if(NODE(id).op==165&&constant(id)>32767)return 7;
    if(NODE(id).op==158)return recordType(NODE(id).extra);
    if(NODE(id).op==164){
        b=lookup(id);if(!b)error65("name");
        return b->kind;
    }
    if(NODE(id).op==151||NODE(id).op==156)return kind(NODE(id).l);
    /* Type 24..31 is a pointer to a record pointer. */
    if(NODE(id).op==152){
        u8 base=kind(NODE(id).l);
        return base>=16?base-8:base==3?1:2;
    }
    if(NODE(id).op==153){
        u8 base=kind(NODE(id).l);
        return base>=8?base+8:base+2;
    }
    if(NODE(id).op==130&&isAddress(kind(NODE(id).r)))return 2;
    if(NODE(id).op==129||NODE(id).op==130)return kind(NODE(id).l);
    return 2;
}
static Binding *member(id)
Ref id;
{
    u8 i,t=kind(NODE(id).l);
    if(NODE(id).extra)t-=8;
    for(i=0;i<nf;i++)
        if(owner[i]==t&&sameName(i,NODE(id).r))return fields+i;
    error65("member");return 0;
}
static PROC gen();
static PROC push65()
{emit65("phx\npha\n");temps+=2;}
#ifndef GEN16
static PROC pushUpper(words)
u8 words;
{
    if(words==4){
        emit65("ldy $37\nphy\nldy $36\nphy\nldy $35\nphy\nldy $34\nphy\n");
        temps+=4;
    }
    if(words>=2){emit65("ldy $33\nphy\nldy $32\nphy\n");temps+=2;}
}
#endif
static PROC pop65()
{emit65("ply\nsty $28\nply\nsty $29\n");temps-=2;}
/* Move AX to the right operand and pop the left operand. */
static PROC restoreAX()
{
    emit65("sta $28\nstx $29\npla\nplx\n");
    temps-=2;
}
static PROC helper();
static PROC scale65(type)
u8 type;
{
    if(type>=16&&type<24){
        push65();literal65(width[type-16]);pop65();helper("mul16");return;
    }
    if(type>=24)type=4;
    if(type>=8)error65("stride");
    if(type==4||type==6)emit65("asl\npha\ntxa\nrol\ntax\npla\n");
}
static u8 address(id)
Ref id;
{
#ifdef GEN16
    Large copy;
    Large *n=&copy;
#else
    Node *n=&NODE(id);
#endif
    Binding *b;
    u8 t;
#ifdef GEN16
    COPY_NODE(id);
#endif
    if(n->op==164){
        b=lookup(id);
        if(!b){
            /* The linker must resolve an external function designator. */
            emit65(".extern ");id65(id);emit65("\n");
            emit65("lda #<");id65(id);emit65("\nldx #>");id65(id);emit65("\n");
            return 6;
        }
        if(b->pos==255){
            u16 off=OFFSETS[b-(Binding*)CACHE];
            emit65("lda #<.v");number65(off);emit65("\nldx #>.v");
            number65(off);emit65("\n");return b->kind;
        }
        if(!b->pos){
            emit65("lda #<");id65(id);emit65("\nldx #>");id65(id);emit65("\n");
            return b->kind;
        }
        emit65("tsx\ntxa\nclc\nadc #");number65(b->pos+temps+frame-128);emit65("\nldx #1\n");
        return b->kind;
    }
    if(n->op==163){
        b=member(id);
        if(n->extra)gen(n->l);else address(n->l);
        emit65("clc\nadc #");number65(b->pos);
        emit65("\npha\ntxa\nadc #0\ntax\npla\n");
        return b->kind;
    }
    if(n->op==152||n->op==160){
        t=kind(n->l);
        if(t>=24&&n->op==152){gen(n->l);return t-8;}
        if(t<3||t>=8)error65("bad pointer");
        if(n->op==160){gen(n->r);scale65(t);push65();}
        gen(n->l);
        if(n->op==160){pop65();emit65("clc\nadc $28\npha\ntxa\nadc $29\ntax\npla\n");}
        return t%2?1:2;
    }
    error65("lvalue");return 0;
}
static PROC helper();
#ifndef GEN16
static PROC bitop(t, op)
u8 t;
char *op;
{
    emit65("ldy #");number65(descriptor[t-32]);emit65("\n");helper(op);
}
#endif
static PROC fetch65(t)
u8 t;
{
#ifndef GEN16
    if(t>=32){bitop(t,"bfread");return;}
#endif
    if(t>4&&t<16&&t!=7)return;
    emit65("sta $28\nstx $29\n");
    if(t==1)emit65("ldx #0\n");
    else emit65("ldy #1\nlda ($28),y\ntax\n");
    emit65("lda ($28)\n");
}
static PROC write65(t)
u8 t;
{
#ifndef GEN16
    if(t>=32){bitop(t,"bfwrite");return;}
#endif
    if(t>4&&t<16&&t!=7)error65("array store");
    emit65("sta ($28)\n");
    if(t!=1)emit65("pha\ntxa\nldy #1\nsta ($28),y\npla\n");
    else emit65("ldx #0\n");
}
static PROC store65(t)
u8 t;
{
    pop65();write65(t);
}
static PROC init65(id)
Ref id;
{
#ifdef GEN16
    Large copy;
    Large *n=&copy;
#else
    Node *n=&NODE(id);
#endif
    if(!id)return;
#ifdef GEN16
    COPY_NODE(id);
#endif
    if(n->op==185){init65(n->l);return;}
    if(n->op==15||n->op==74){init65(n->l);init65(n->r);}
    if(n->op==79){
        Ref target=n->l;
        if(NODE(target).op==56)target=NODE(target).l;
#ifdef GEN16
        NODE(id).op=149;NODE(id).l=target;dirty=1;
#else
        n->op=149;n->l=target;
#endif
        gen(id);
    }
}
static PROC helper(name)
char *name;
{
    emit65(".extern _");emit65(name);emit65("\njsr _");emit65(name);emit65("\n");
}
static PROC branchFalse(id)
Ref id;
{
    emit65("stx $28\nora $28\nbne .t");number65(labelBase+id);
    label65("\njmp .f",id,"\n");label65(".t",id,":\n");
}
/* Dispatch before the body, then emit the body in source order so
 * adjacent labels and falling through to the next arm work as in V7. */
static Ref breakId,otherwise;
static u8 breakFrame;
static PROC cases65(id)
Ref id;
{
#ifdef GEN16
    Large copy;
    Large *n=&copy;
#else
    Node *n=&NODE(id);
#endif
    u16 v;
again:
    if(!id)return;
#ifdef GEN16
    COPY_NODE(id);
#endif
#ifndef GEN16
    n=&NODE(id);
#endif
    switch(n->op){
    case 92:
        if(n->l)error65("case local");
        cases65(n->r);return;
    case 12:cases65(n->r);id=n->l;goto again;
    case 110:cases65(n->l);id=n->r;goto again;
    case 112:
        v=constant(n->l);
        emit65("cpx #");number65(v>>8);label65("\nbne .n",id,"\n");
        emit65("cmp #");number65(v&255);label65("\nbne .n",id,"\n");
        label65("jmp .k",id,"\n");label65(".n",id,":\n");return;
    case 113:
        if(otherwise)error65("default");
        otherwise=id;
    }
}
/* Statement lists are left-recursive. Thread their unused extra
 * bytes forward so flat source does not exhaust the CPU stack. */
static PROC sequence(id, op)
Ref id;
u8 op;
{
#ifdef GEN16
    Ref next=0;
    while(id&&NODE(id).op==op){
        setExtra(id,next);
        next=id;id=NODE(id).l;
    }
    gen(id);
    while(next){
        gen(NODE(next).r);
        next=NODE(next).extra;
    }
#else
    u8 next=0;
    Node *n;
    while(id){
        n=&NODE(id);
        if(n->op!=op)break;
        n->extra=next;next=id;id=n->l;
    }
    gen(id);
    while(next){
        n=&NODE(next);gen(n->r);next=n->extra;
    }
#endif
}
/* Keep the recursive dispatcher within a 12 KiB native code bank.
 * These leaves run only after the operand addresses have been prepared. */
static PROC recordCopy(id,r,t)
Ref id;
Ref r;
Ref t;
{
    if(address(r)!=t)error65("record type");
    pop65();
    emit65("sta $2a\nstx $2b\nldy #");number65(width[t-8]);
    label65("\n.cpy",id,":\n");emit65("dey\nlda ($2a),y\nsta ($28),y\ntya\n");
    label65("bne .cpy",id,"\n");emit65("lda $28\nldx $29\n");
}

static PROC binary65(op,l,r,t,extra)
u8 op;
Ref l;
Ref r;
Ref t;
Ref extra;
{
    u8 uns;
    Ref m;
    char *ins;
    uns=kind(l)==7||((op==128||op==126)&&kind(r)==7);
    if(op==132)helper("mul16");
    else if(op==128)helper(extra=='/'?(uns?"udiv16":"div16"):(uns?"umod16":"mod16"));
    else if(op==131)helper(extra=='<'?"shl16":uns?"ushr16":"shr16");
    else if(op==133)helper(extra=='='?"eq16":"ne16");
    else if(op==126){
        m=extra;
        if(uns)helper(m=='<'?"ult16":m=='>'?"ugt16":m=='l'?"ule16":"uge16");
        else helper(m=='<'?"lt16":m=='>'?"gt16":m=='l'?"le16":"ge16");
    }else{
        if(op==129){ins="adc";emit65("clc\n");}
        else if(op==130||op==154){ins="sbc";emit65("sec\n");}
        else ins=op==134?"and":op==135?"ora":"eor";
        emit65(ins);emit65(" $28\npha\ntxa\n");emit65(ins);emit65(" $29\ntax\npla\n");
    }
    if(t)store65(t);
}

static PROC gen(id)
Ref id;
{
#ifdef GEN16
    Large *n;
    Ref extra;
#else
    Node *n;
#endif
    Ref l,r;
    u8 op;
    Ref m,save,prior,t;
    u16 old;u8 base;
    /* Consecutive case labels consume no additional expression stack. */
    while(id&&NODE(id).op==110){
        label65(".k",NODE(id).l,":\n");
        id=NODE(id).r;
    }
    if(!id)return;
    /* Read once before any other page lookup. Only l, r, op and extra
     * need to survive recursion. This saves six bytes per tree level. */
    n=&NODE(id);
    l=n->l;r=n->r;op=n->op;
#ifdef GEN16
    extra=n->extra;
#define EXTRA65 extra
#else
#define EXTRA65 n->extra
#endif
    if(op==1||op==12){sequence(id,op);return;}
#ifdef GEN16
    if(++depth65>25)error65("expr depth");
#else
    if(++depth65>20)error65("expr depth");
#endif
    switch(op){

    case 5:recordType(l);break;
    case 6:
#ifdef GEN16
        /* A global declaration may follow a complete function. Its
         * arguments have gone out of scope, even on the same page. */
        trimNames(ng);
#endif
        bind65(l,EXTRA65,3);break;
    case 8:
#ifdef GEN16
        m=l;l=NODE(m).l;trimNames(ng);argc65=frame=0;
        argc65=NODE(m).extra;
        bind65(NODE(m).r,2,0);
#else
        l=NODE(l).l;trimNames(ng);argc65=frame=0;
        argc65=NODE(n->l).extra; /* stack-only signature reserves AX */
        bind65(NODE(n->l).r,2,0);
#endif
        emit65(".globl ");id65(l);emit65("\n");id65(l);emit65(":\n");
        if(argc65){emit65("phx\npha\n");frame=2;}
        gen(r);
#ifndef GEN16
        if(id!=NODE(0).r)
#endif
        {literal65(0);ret65();}break;
    case 127:gen(l);gen(r);break;
    case 158:gen(l);if(EXTRA65==1)emit65("ldx #0\n");break;
    case 101:
        prior=breakId;base=breakFrame;breakId=id;breakFrame=frame;
        gen(l);otherwise=0;cases65(r);
        if(otherwise)label65("jmp .k",otherwise,"\n");
        else label65("jmp .f",id,"\n");
        gen(r);label65(".f",id,":\n");breakId=prior;breakFrame=base;break;
    case 106:label65("jmp .k",l,"\n");break;

    case 98:case 99:case 100:
        prior=breakId;base=breakFrame;breakId=id;breakFrame=frame;
        save=loopId;old=loopFrame;loopId=id;loopFrame=frame;
        if(op==100)gen(NODE(l).l);
        label65(".w",id,":\n");
        if(op!=99){
            m=op==98?l:NODE(l).r;
            if(m){gen(m);branchFalse(id);}
        }
        gen(op==99?l:op==98?r:EXTRA65);
        label65(".c",id,":\n");
        if(op==100)gen(r);
        if(op==99){gen(r);branchFalse(id);}
        label65("jmp .w",id,"\n");label65(".f",id,":\n");
        loopId=save;loopFrame=old;breakId=prior;breakFrame=base;break;
    case 102:case 103:
        t=op==102?breakId:loopId;
        if(!t)error65("loop");
        for(m=frame;m>(op==102?breakFrame:loopFrame);m--)emit65("ply\n");
        label65(op==102?"jmp .f":"jmp .c",t,"\n");break;
    case 96:case 97:
        gen(l);branchFalse(id);gen(r);
        if(op==97)label65("jmp .z",id,"\n");
        label65(".f",id,":\n");
        if(op==97){gen(EXTRA65);label65(".z",id,":\n");}
        break;
    case 9:bind65(l,2,1);gen(r);break;
    /* The outer block and frame survive across packed statement lists. */
#ifndef GEN16
    case 184:gen(l);if(r){literal65(0);ret65();}break;
#endif
    case 92:
        save=frame;old=nv;bind65(l,0,2);init65(l);gen(r);
#ifndef GEN16
        if(NODE(0).r&&id==NODE(1).r)break;
#endif
        while(frame>save){emit65("ply\n");frame--;}
        trimNames(old);break;
    case 137:case 138:
        gen(l);branchFalse(id);
        if(op==137)gen(r);else literal65(1);
        label65("jmp .z",id,"\n");label65(".f",id,":\n");
        if(op==138)gen(r);else literal65(0);
        label65(".z",id,":\n");helper("not16");helper("not16");break;
    case 157:
        t=kind(l);
        if(NODE(l).op==167){
            char *str=TOK(l)+1;
            u16 length=1;
            while(*str!='"'){if(*str==92)str++;str++;length++;}
            literal65(length);
        }else if(NODE(l).op==163)literal65(member(l)->size);
        else literal65(NODE(l).op==164?lookup(l)->size:t==1?1:2);
        break;
    case 147:
        gen(l);branchFalse(id);gen(r);label65("jmp .z",id,"\n");
        label65(".f",id,":\n");gen(EXTRA65);label65(".z",id,":\n");break;
    case 149:case 139:case 140:case 141:case 142:case 143:case 144:case 145:case 146:
        /* A call such as n=setjmp(env) can return twice. Compute the
         * target afterwards: no live address may remain below the frame. */
        if(op==149&&NODE(r).op==162&&NODE(l).op==164){
            gen(r);push65();t=address(l);
            restoreAX();write65(t);break;
        }
        t=address(l);push65();
        if(op==149&&t>=8&&t<16){
            /* Record assignment copies the packed bytes, including unions. */
            recordCopy(id,r,t);
            break;
        }
        if(op==149)gen(r);
        else{
            fetch65(t);push65();gen(r);
            if(op==141||op==142)scale65(t);
            restoreAX();
            op=op==139?132:op==140?128:op==141?129:op==142?130:op==143?131:op-10;
            goto arithmetic;
        }
        store65(t);break;
    case 151:case 156:
        t=address(l);push65();fetch65(t);
        if(op==151)emit65("sta $2c\nstx $2d\n");
        emit65(EXTRA65=='+'?"clc\nadc #":"sec\nsbc #");number65(t==4?2:1);
        emit65(EXTRA65=='+'?"\npha\ntxa\nadc #0\ntax\npla\n":"\npha\ntxa\nsbc #0\ntax\npla\n");
        store65(t);
        if(op==151)emit65("lda $2c\nldx $2d\n");
        break;
    case 104:literal65(0);ret65();break;
    case 105:gen(l);ret65();break;
    case 164:case 152:case 160:case 163:t=address(id);fetch65(t);break;
    case 153:if(address(l)>=32)error65("bit address");break;
    case 159:
        t=recordType(EXTRA65);
        literal65(t>=8?width[t-8]:t==1?1:2);break;
    case 155:gen(l);helper(EXTRA65=='!'?"not16":"inv16");break;
#ifndef GEN16
    case 181:
        /* Wide results occupy AX and $32:$33. The right operand is
         * stacked before the left, so nested operators keep their values. */
        m=temps;
        if(r){
            gen(r);
            pushUpper(EXTRA65>=30&&EXTRA65<=34?4:
                      EXTRA65>=8&&EXTRA65!=25?2:1);
            push65();
        }
        gen(l);
        emit65(".extern _w");number65(EXTRA65);
        emit65("\njsr _w");number65(EXTRA65);emit65("\n");
        while(temps>m){emit65("ply\n");temps--;}
        break;
#endif
    case 180:case 165:literal65(constant(id));break;
    case 167:string65(id);break;
    case 161:case 162:
        m=temps;
        while(r&&NODE(r).op==125){gen(NODE(r).r);
#ifndef GEN16
            pushUpper(NODE(r).extra);
#endif
            push65();r=NODE(r).l;}
        gen(r);
        if(NODE(l).op!=164||lookup(l)){
            push65();
            gen(NODE(l).op==152?NODE(l).l:l);
            restoreAX();
            helper("indcall");
        }else{
            emit65(".extern ");id65(l);emit65("\njsr ");id65(l);emit65("\n");
        }
        while(temps>m){emit65("ply\n");temps--;}break;
    case 126:case 128:case 131:case 133:
    case 132:case 129:case 130:case 134:case 135:case 136:case 154:
        gen(op==154?l:r);
        /* For pointer differences subtract addresses first, then divide
         * the signed byte distance by the element width. */
        if(op==130 && isAddress(kind(r))){
            m=kind(l);
            if(m==4||m==6||(m>=16&&m<32)){
                push65();gen(l);pop65();
                emit65("sec\nsbc $28\npha\ntxa\nsbc $29\ntax\npla\n");
                push65();literal65(m>=16&&m<24?width[m-16]:2);
                restoreAX();
                helper("div16");break;
            }
        }
        if(op==129||op==130)scale65(kind(l));
        push65();
        if(op==154)literal65(0);else gen(l);
        pop65();
        t=0;
arithmetic:
        binary65(op,l,r,t,EXTRA65);
        break;
    default:error65("tree");
    }
#undef EXTRA65
    depth65--;
}
#ifdef HOST
int generate65(text)
char *text;
{
    sourceText=text;
    if(setjmp(errors))return 1;
    gen(IRROOT);fputs(outputText,stdout);return 0;
}
#else
int program(argc, argv)
int argc;
char **argv;
{
    /* The output buffer is free once the final page has been written. */
    char *cmd=outputText;
    char *option=argv[1];
    u8 page;
#ifndef __PCC65__
    /* Both tree formats share the same final instruction pass. The
     * historical self-hosted generators keep their original protocol. */
    char *nextPass=STORE->raw?"/bin/as":"/lib/c2";
#endif
#ifdef GEN16
    if(argc!=3||!INFO->root||INFO->root>INFO->count)return 1;
    oldPage=255;
#else
    if(argc!=3||IRMAGIC!=153)return 1;
#endif
#ifdef __PCC65__
    memset(heads,0,256);
#endif
    allocated=1;
    if(setjmp(errors)){closeNames();freePages();if(saved)vol->unlink(dest,0);return 1;}

    IRMAGIC=0;
#ifdef __PCC65__
    /* flush65 runs in a different overlay. Keep the destination in
     * resident memory for the entire lifetime of the output stream. */
    dest=*option=='S'?argv[2]:asmPath;
#else
    dest=*option=='S'&&STORE->raw?argv[2]:"/tmp/.pcc.s";
#endif
#ifdef GEN16
    gen(INFO->root);
#else
    if(STORE->treeStart==STORE->count)gen(IRROOT);
    else for(page=STORE->treeStart;page<STORE->count;page+=2){
        sourceBlock(page,(char*)IR);
        sourceBlock(page+1,(char*)IR+512);
        if(NODE(NODE(0).op).op!=184)trimNames(ng);
        gen(NODE(0).op);
        labelBase+=256;
    }
#endif
    closeNames();
#if !defined(__PCC65__) && !defined(GEN16)
    /* The final page is still in MAIN. For short compiler-generated
     * assembly, hand it to as directly. The symbol cache is dead now.
     * -S and longer streams keep the conventional on-disk path. */
    if(!saved&&length65&&*option!='S'){
        freePages();
        memcpy((char*)0xf00,outputText,length65);
        *(u8*)0x7500=length65;
        strcpy(cmd,*option=='c'?"-o ":*option=='3'?"-3 ":"-P ");
        strcat(cmd,argv[2]);strcat(cmd," -T \034");
        strcpy(os->arguments,cmd);os->command=nextPass;
        os->monitor->m->refresh=7;
        return 0;
    }
#endif
    if(length65)flush65(length65);
    freePages();
    if(!saved)error65("output");
#ifdef __PCC65__
    if(*option!='S'){
#else
    if(*option!='S'||!STORE->raw){
#endif
        strcpy(cmd,*option=='S'?"-S ":*option=='c'?"-o ":*option=='3'?"-3 ":"-P ");
        strcat(cmd,argv[2]);strcat(cmd," -T /tmp/.pcc.s");
        strcpy(os->arguments,cmd);
#ifdef __PCC65__
        os->command="/bin/as";
#else
        os->command=nextPass;
#endif
        os->monitor->m->refresh=7;
    }
    return 0;
}
#endif
