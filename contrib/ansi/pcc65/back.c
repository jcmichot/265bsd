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
    char *buf=(char*)PCC_WORK;
    if(tokTag!=page+1){
        sourceBlock(page,buf);sourceBlock(page+1,buf+512);
        tokTag=page+1;
    }
    return buf+(at&511);
}
#undef TOK
#define TOK(i) token65(NODE(i).l+((u16)256)*NODE(i).r)
#define outputText ((char*)(PCC_WORK+0x400u))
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
/* Decode one C89 execution character. Both literal emitters and sizeof
 * use this routine so an escape contributes exactly one target byte. */
#if defined(__CC65__) && !defined(PCC_BRK32)
extern u16 __fastcall__ pcaescape(char **cursor);
static u8 executionChar(char **cursor)
{
    u16 v=pcaescape(cursor);
    if(v>255)error65("escape range");
    return v;
}
#else
static u8 executionChar(char **cursor)
{
    static const char keys[]="abfnrtv";
    char *p=*cursor,*q;
    u8 c=*p++,base,n=0,d;
    u16 v=0;
    if(c==92){
        c=*p++;
        if(c=='x'||(c>='0'&&c<='7')){
            base=c=='x'?16:8;
            if(base==8)--p;
            while(*p){
                d=*p;
                if(d>='0'&&d<='9')d-='0';
                else if(d>='a'&&d<='f')d-='a'-10;
                else if(d>='A'&&d<='F')d-='A'-10;
                else break;
                if(d>=base||(base==8&&n==3))break;
                v=v*base+d;
                if(v>255)error65("escape range");
                ++p;++n;
            }
            if(!n)error65("hex escape");
            c=v;
        }else{
            q=strchr(keys,c);
            if(q)c="\a\b\f\n\r\t\v"[q-keys];
            else if(c!=63&&c!=92&&c!=39&&c!=34)error65("escape range");
        }
    }
    *cursor=p;return c;
}
#endif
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
#if defined(GEN16) && defined(__CC65__) && !defined(PCC_BRK32)
/* Keep the record metadata resident; reuse the dead TAIL page as
 * the full symbol cache. 512 bytes replace 400 bytes of metadata. */
static u16 symbols[72];
#define SCRATCH_SYMBOL_CACHE
#elif defined(GEN16)
#define symbols ((u16*)PCC_STATE)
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
#if !defined(HOST) && !defined(PCC_BRK32) && !defined(__PCC65__)
/* The X80 symbol store grows by pages. Its limit is the free RAM prefix
 * plus full V7 file pages, bounded by the 8-bit logical page number. */
#define X80_SYMBOL_ARENA
static u16 symbolLimit;
#define SYMLIMIT symbolLimit
#else
#define SYMLIMIT 1024
#endif
/* Guest bootstrap overlays are capped at 11200 bytes. Reserve the
 * last KiB above them for the hash buckets and page cache. */
#ifdef PCC_SYM_OVERLAY
/* More buckets cost 768 resident bytes but bound the disk lookups
 * for large source files. Keep the public symbol limit unchanged. */
static u16 heads[512],bucket,hashBits;
/* One-based link is at most 1024. The five unused bits hold a
 * fingerprint; a match still performs the full spelling comparison. */
#define LINK_MASK 2047u
#define HASH_MASK 0xf800u
#elif defined(__PCC65__)
#define heads ((u16*)0xbc00)
static u8 bucket;
#else
#if defined(GEN16) && defined(__CC65__) && !defined(PCC_BRK32)
/* The output cursor uses $0e00..$0eff; $0f00..$0fff is free in
 * the large generator (the record fields are resident). */
#define heads ((u16*)(PCC_WORK+0x500u))
#define SCRATCH_HEADS
#else
static u16 heads[128];
#endif
static u8 bucket;
#endif
#ifdef PCC_SYM_OVERLAY
/* Overlay zero is a private writable 8 KiB table, loaded exactly once.
 * The BRK32 supervisor saves this window along with the process context. */
#pragma rodata-name(push,"OV0")
const u8 symbolWindowMarker=0;
#pragma rodata-name(pop)
#define CACHE (((u16*)0xa000)+((u16)nvPage*256))
static PROC closeNames(void){}
#elif defined(HOST)
static u16 allNames[4096];
#define CACHE (allNames+((nvPage)*256))
#else
#ifdef __PCC65__
#define CACHE ((u16*)0xbe00)
#elif defined(SCRATCH_SYMBOL_CACHE)
#define CACHE ((u16*)PCC_STATE)
#else
static u16 cache65[256];
#define CACHE cache65
#endif
#define SYMFILE "/tmp/.pca.sym"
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
#if !defined(HOST) && !defined(PCC_SYM_OVERLAY)
    if(p==nvPage)return;
    if(modified)nameIO(2,nvPage);
    if(p<allocated)nameIO(1,p);
    else allocated=p+1;
    modified=0;
#endif
    nvPage=p;
}
#ifdef PCC_SYM_OVERLAY
static u16 nameHash(char *p)
{
    u16 h=0;
    while(isalnum(*p)||*p=='_')h=h*13+*p++;
    return h;
}
/* Lookup compares against a stable local key. One cached source page is
 * enough for all names that do not cross a 512-byte boundary. */
static char namePage[512];
static u8 nameTag;
static u8 equalKey(u16 at,char *key)
{
    u8 page=at>>9;
    char *p;
    if((at&511)>500)p=token65(at);
    else{
        if(nameTag!=page+1){
            sourceBlock(page,namePage);nameTag=page+1;
        }
        p=namePage+(at&511);
    }
    while(isalnum(*p)||*p=='_')if(*p++!=*key++)return 0;
    return !isalnum(*key)&&*key!='_';
}
#else
static u8 nameHash(p)
char *p;
{
    u8 h=0;
    while(isalnum(*p)||*p=='_')h=h*13+*p++;
    return h&127;
}
#endif
static Binding *lookup(id)
Ref id;
{
    u16 i;
#ifdef PCC_SYM_OVERLAY
    char key[13];
    memcpy(key,TOK(id),12);key[12]=0;
    hashBits=nameHash(key);bucket=hashBits&511;
#else
    bucket=nameHash(TOK(id));
#endif
    i=heads[bucket];
    while(i){
        --i;
        selectName(i);
#ifdef PCC_SYM_OVERLAY
        if((LINKS[i&63]&HASH_MASK)==(hashBits&HASH_MASK)&&
           equalKey(OFFSETS[i&63],key))return VAR(i);
#else
        if(equalAt(OFFSETS[i&63],id))return VAR(i);
#endif
#ifdef PCC_SYM_OVERLAY
        i=LINKS[i&63]&LINK_MASK;
#else
        i=LINKS[i&63];
#endif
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
#ifdef PCC_SYM_OVERLAY
    LINKS[i]=heads[bucket]|(hashBits&HASH_MASK);
#else
    LINKS[i]=heads[bucket];
#endif
    heads[bucket]=++nv;
#if !defined(HOST) && !defined(PCC_SYM_OVERLAY)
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
#ifdef PCC_SYM_OVERLAY
        heads[nameHash(token65(OFFSETS[i]))&511]=LINKS[i]&LINK_MASK;
#elif defined(HOST)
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
    if(NODE(id).extra&&NODE(id).extra!=7)error65("wide literal");
#endif
    if(NODE(id).op!=165)error65("constant");
    p=TOK(id);
    if(*p!=39)return wordValue(p);
    ++p;
    {u8 c=executionChar(&p);if(*p!=39)error65("character constant");return c;}
}
/* 80..87 represent arrays of records. A binding retains this kind
 * for sizeof and lvalue emission; an expression decays to 16..23. */
#define RECORD_ARRAY 80
#define recordArray(t) ((t)>=RECORD_ARRAY&&(t)<RECORD_ARRAY+8)
#define decayRecord(t) ((t)-RECORD_ARRAY+16)
/* Packed Apple structures. A record type is 8..15, a pointer to it
 * 16..23. Field offsets are scoped by the tag, not by the member name. */
#ifdef GEN16
/* The compact tree area is free until the page buffer at $7300. */
#define MAXFIELDS 64
#ifdef SCRATCH_SYMBOL_CACHE
static Binding fields[MAXFIELDS];
#else
#define fields ((Binding*)(PCC_STATE+0x100u))
#endif
#else
#define MAXFIELDS 32
#ifdef HOST
static Binding fields[32];
#else
#define fields ((Binding*)(PCC_WORK+0x580u))
#endif
#endif
#define TAGBASE (MAXFIELDS)
/* No initial contents required. IR ends at $7501 and STORE starts at $75b0. */
#if defined(__CC65__) && !defined(PCC_BRK32)
#pragma bss-name(push,"PCCWORK")
#endif
static u8 unions[8],owner[MAXFIELDS];
static Ref tag[8];
#ifndef GEN16
static u8 descriptor[32];
#endif
#if defined(__CC65__) && !defined(PCC_BRK32)
#pragma bss-name(pop)
#endif
static u8 nf,ns,bitpos,width[8];
/* Thread left-associated lists using their unused extra field.
 * The next reference survives page eviction; no pointer is retained.
 * Only list opcodes with unused extra fields may use this helper. */
static Ref threadList(Ref *id,u8 op)
{
    Ref head=0,at=*id;
    while(at&&NODE(at).op==op){
#ifdef GEN16
        setExtra(at,head);
#else
        NODE(at).extra=head;
#endif
        head=at;at=NODE(at).l;
    }
    *id=at;return head;
}

/* Each generator is still an X80 command. Its private code pages share
 * the top of the command window; resident dispatch and BSS never move.
 * No kernel overlay, BRK allocation, or extra auxiliary bank is needed.
 * Scope is distinct from the cached page, so calls from resident code
 * retain the last page. Calls crossing active pages restore the caller.
 */
#if defined(__CC65__) && !defined(PCC_BRK32)
#define GEN_PAGES
#define PAGE_A _Pragma("code-name (push, \"GENA\")")
#define PAGE_B _Pragma("code-name (push, \"GENB\")")
#define PAGE_C _Pragma("code-name (push, \"GENC\")")
#define PAGE_END _Pragma("code-name (pop)")
static u8 loadedCode, activeCode;
static u16 codeInode[3],codeSize[3];
static void loadCode(u8 page)
{
    u8 i=page-1;
    if(loadedCode==page)return;
    if(!codeInode[i]){
#ifdef GEN16
        codeInode[i]=vol->find(page==1?"/lib/pcag16a":page==2?"/lib/pcag16b":"/lib/pcag16c");
#else
        codeInode[i]=vol->find(page==1?"/lib/pca2a":page==2?"/lib/pca2b":"/lib/pca2c");
#endif
        if(!codeInode[i]||vol->size(codeInode[i])>0x0ca0u)
            error65("generator page");
        codeSize[i]=(u16)vol->size(codeInode[i]);
    }
    if(!codeSize[i]||vol->read(codeInode[i],0,(void*)0xb360,
                             codeSize[i])!=codeSize[i])
        error65("generator read");
    loadedCode=page;
}
static u8 enterCode(u8 page)
{
    u8 old=activeCode;
    loadCode(page);activeCode=page;return old;
}
static void leaveCode(u8 old)
{
    activeCode=old;
    if(old)loadCode(old);
}
#else
#define PAGE_A
#define PAGE_B
#define PAGE_C
#define PAGE_END
#endif
static PROC stringImpl(Ref id,u8 sizeOnly);
static PROC string65(Ref id,u8 sizeOnly)
{
#ifdef GEN_PAGES
    u8 old=enterCode(3);
#endif
    stringImpl(id,sizeOnly);
#ifdef GEN_PAGES
    leaveCode(old);
#endif
}
PAGE_C
static PROC stringImpl(Ref id,u8 sizeOnly)
{
    char *p=TOK(id)+1;
    u16 length=1;
    u8 parts=NODE(id).extra;
    if(!sizeOnly){
        emit65("lda #<.s");number65(labelBase+id);emit65("\nldx #>.s");number65(labelBase+id);
        emit65("\njmp .e");number65(labelBase+id);emit65("\n.s");number65(labelBase+id);emit65(":\n");
    }
    do{
        while(*p!='"'){
            u8 c=executionChar(&p);
            if(sizeOnly)length++;
            else{emit65(".byte ");number65(c);emit65("\n");}
        }
        if(!--parts)break;
        p++;while(isspace(*p))p++;
        p++;
    }while(1);
    if(sizeOnly)literal65(length);
    else{emit65(".byte 0\n.e");number65(labelBase+id);emit65(":\n");}
}
PAGE_END
static PROC bind65(Ref id,Ref type,u8 mode);
static PROC bindImpl(Ref id,Ref type,u8 mode);
static u8 recordType(Ref id);
static u8 recordImpl(Ref id);
static PROC bind65(Ref id,Ref type,u8 mode)
{
#ifdef GEN_PAGES
    u8 old;
    if(!id)return;
    old=enterCode(1);
#endif
    bindImpl(id,type,mode);
#ifdef GEN_PAGES
    leaveCode(old);
#endif
}
static u8 recordType(Ref id)
{
    u8 result;
#ifdef GEN_PAGES
    u8 old;
#endif
    if(id<=7)return id;
#ifdef GEN_PAGES
    old=enterCode(1);
#endif
    result=recordImpl(id);
#ifdef GEN_PAGES
    leaveCode(old);
#endif
    return result;
}
PAGE_A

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
    if(n->op==45){
        Ref next=threadList(&id,45);
        layout(id,rec);
        while(next){layout(NODE(next).r,rec);next=NODE(next).extra;}
        return;
    }
    if(n->op!=46)error65("field type");
    bindImpl(n->l,n->extra,rec);
}
static u8 recordImpl(Ref id)
{
    u8 i,anon,pointers=0;
    Ref name;
    while(id>7&&NODE(id).op==56){
        pointers++;id=NODE(id).extra;
    }
    if(id<=7){i=id;goto result;}
    name=NODE(id).l;
    anon=NODE(name).op==42;
    for(i=0;i<ns;i++){
        if(anon?tag[i]==name:!tag[i]&&sameName(TAGBASE+i,name))goto existing;
    }
    if(ns==8||NODE(id).op!=40)error65("struct tag");
    symbols[TAGBASE+ns]=position(name);
    unions[ns]=NODE(id).extra;tag[ns++]=anon?name:0;
    bitpos=0;layout(NODE(id).r,i+8);
existing:
    i+=8;
result:
    while(pointers--){
        if(i==1||i==2)i+=2;
        else if(i>=8&&i<24)i+=8;
        else error65("ptr alias");
    }
    return i;
}
static Binding *member(Ref id);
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
        Ref next=threadList(&id,82);
        dataValues(id,size);
        while(next){dataValues(NODE(next).r,size);next=NODE(next).extra;}
        return;
    }
#endif
    emit65(size==1?".byte ":".word ");
    number65(constant(id));emit65("\n");
}
static PROC bindImpl(Ref id,Ref type,u8 mode)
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
        Ref next=threadList(&id,op);
        bindImpl(id,type,mode);
        while(next){bindImpl(NODE(next).r,type,mode);next=NODE(next).extra;}
        return;
    }
    if(op==17){bindImpl(n->l,n->extra,1);return;}
    if(op==15||op==185){
        bindImpl(n->l,0,2);bindImpl(n->r,n->extra,op==185?4:2);return;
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
    type=recordImpl(type);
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
        if(!mode||(NODE(NODE(id).r).op!=165&&NODE(NODE(id).r).op!=180))error65("array size");
        bytes=constant(NODE(id).r);
        if(type>=8&&type<16){
            u8 stride=width[type-8];
            if(op==79||op==80||!stride||!bytes||
               bytes>(mode==3?32767u:255u)/stride)error65("record array size");
            bytes*=stride;type+=RECORD_ARRAY-8;
        }else{
            if(type>2||!bytes||bytes>(mode==3?(type==1?32767:16383):64))error65("array size");
            bytes*=type;type+=4;
        }
        id=NODE(id).l;
    }
    if(!id)return;
    if(NODE(id).op!=164)error65("declarator");
    if(mode>=8){
        if(nf==MAXFIELDS)error65("fields");
        if(type==1)bytes=1;
        else if(type>=8&&type<16)bytes=width[type-8];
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
#if !defined(HOST) && !defined(PCC_SYM_OVERLAY)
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
PAGE_END
/* In a subtraction both arrays and pointers denote addresses. */
static u8 isAddress(t)
u8 t;
{
    return (t>=3&&t<=6)||(t>=16&&t<32);
}
static PROC linkExpr(Ref id,u8 slot,Ref value,u8 op)
{
#ifdef GEN16
    Large *n=&NODE(id);
#else
    Node *n=&NODE(id);
#endif
    if(slot==0)n->l=value;
    else if(slot==1)n->r=value;
    else n->extra=value;
    n->op=op;
#ifdef GEN16
#ifdef PCC_SYM_OVERLAY
    treeDirty[(INFO->first+(id>>6))&3]=1;
#else
    dirty=1;
#endif
#endif
}

/* Common integer/pointer result for operators that use both types. */
static u8 resultKind(u8 op,u8 left,u8 right)
{
    if(op==130&&isAddress(left)&&isAddress(right))return 2;
    if((op==129||op==130)&&isAddress(left))return left;
    if(op==129&&isAddress(right))return right;
    return left==7||right==7?7:2;
}
static u8 kindImpl(Ref id);
static Binding *memberImpl(Ref id);
static u8 kind(Ref id)
{
    u8 result;
#ifdef GEN_PAGES
    u8 old=enterCode(2);
#endif
    result=kindImpl(id);
#ifdef GEN_PAGES
    leaveCode(old);
#endif
    return result;
}
static Binding *member(Ref id)
{
    Binding *result;
#ifdef GEN_PAGES
    u8 old=enterCode(2);
#endif
    result=memberImpl(id);
#ifdef GEN_PAGES
    leaveCode(old);
#endif
    return result;
}
PAGE_B
static Binding *memberOf(Ref id,u8 type)
{
    u8 i;
    if(NODE(id).extra)type-=8;
    for(i=0;i<nf;i++)
        if(owner[i]==type&&sameName(i,NODE(id).r))return fields+i;
    error65("member");return 0;
}
static Binding *memberImpl(Ref id)
{
    u8 type=kindImpl(NODE(id).l);
    return memberOf(id,type);
}
/* Type inference uses the same temporary parent links as emission.
 * The left type is saved only in unused extra fields or in the high
 * bit of the / or % operator byte. All original operator data is
 * restored before the tree is returned to the caller. */
static u8 kindImpl(Ref id)
{
    Ref parent=0,next;
    u8 op,type=2,left;
    Binding *b;
down:
    op=NODE(id).op;
    if(op==164){
        b=lookup(id);if(!b)error65("name");
        type=b->kind;if(recordArray(type))type=decayRecord(type);
    }else if(op==158)type=recordType(NODE(id).extra);
    else if(op==167)type=3;
    else if(op==165)type=NODE(id).extra==7||constant(id)>32767?7:2;
    else if((op==129||op==130)&&NODE(id).extra)
        type=NODE(id).extra;
    else if(op==147||op==127){
        next=NODE(id).r;
        linkExpr(id,1,parent,op);parent=id;id=next;goto down;
    }else if((op>=128&&op<=132)||(op>=134&&op<=136)||
             (op>=139&&op<=149)||op==151||op==152||op==153||
             op==154||(op==155&&NODE(id).extra=='~')||
             op==156||op==160||op==163){
        next=NODE(id).l;
        linkExpr(id,0,parent,op);parent=id;id=next;goto down;
    }else type=2;
up:
    if(!parent)return type;
    op=NODE(parent).op;
    if(op>=220){ /* conditional: false operand returned */
        left=op-220;next=NODE(parent).extra;
        linkExpr(parent,2,id,147);
        type=left==type&&type>=3&&type!=7?type:resultKind(129,left,type);
    }else if(op>=192){ /* binary right operand returned */
        op-=64;next=NODE(parent).r;
        linkExpr(parent,1,id,op);
        left=NODE(parent).extra;
        if(op==128){
            linkExpr(parent,2,left&127,op);
            left=left&128?7:2;
        }
        type=resultKind(op,left,type);
        if(op!=128)
            linkExpr(parent,2,op==129||op==130?type:0,op);
    }else if(op==127||op==147){
        next=NODE(parent).r;linkExpr(parent,1,id,op);
        if(op==147){
            id=NODE(parent).extra;
            linkExpr(parent,2,next,220+(type<32?type:7));goto down;
        }
    }else{
        next=NODE(parent).l;linkExpr(parent,0,id,op);
        if(op==128||op==129||op==130||op==132||
           (op>=134&&op<=136)){
            left=type;
            if(op==128)left=NODE(parent).extra|(type==7?128:0);
            linkExpr(parent,2,left,op);
            id=NODE(parent).r;
            linkExpr(parent,1,next,op+64);goto down;
        }
        if(op==163){
            b=memberOf(parent,type);type=b->kind;
            if(recordArray(type))type=decayRecord(type);
            else if(type>=32)type=7;
        }else if(op==152||op==160)
            type=type>=16?type-8:(type==3||type==5)?1:2;
        else if(op==153)type=type>=8?type+8:type+2;
        else if(op==131||op==154||op==155)type=type==7?7:2;
    }
    id=parent;parent=next;goto up;
}
PAGE_END
static PROC gen();
static PROC push65()
{if((u16)temps+frame+2>255)error65("6502 stack capacity");
 emit65("phx\npha\n");temps+=2;}
#ifndef GEN16
static u8 wideWords(u8 op)
{
    if(op>=30&&op<=34)return 4;
    return op>=8&&op!=25?2:1;
}
static PROC pushUpper(words)
u8 words;
{
    if((u16)temps+frame+(words==4?6:words>=2?2:0)>255)error65("6502 stack capacity");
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
static u8 addressImpl(Ref id);
static u8 address(Ref id)
{
    u8 result;
#ifdef GEN_PAGES
    u8 old=enterCode(2);
#endif
    result=addressImpl(id);
#ifdef GEN_PAGES
    leaveCode(old);
#endif
    return result;
}
PAGE_B
static u8 addressImpl(Ref id)
{
#ifdef GEN16
    Large copy;
    Large *n=&copy;
#else
    Node *n=&NODE(id);
#endif
    Binding *b;
    u8 t,outer=0;
    u16 offset=0;
again:
#ifdef GEN16
    COPY_NODE(id);
#else
    n=&NODE(id);
#endif
    if(n->op==164){
        b=lookup(id);
        if(!b){
            /* The linker must resolve an external function designator. */
            emit65(".extern ");id65(id);emit65("\n");
            emit65("lda #<");id65(id);emit65("\nldx #>");id65(id);emit65("\n");
            t=6;goto done;
        }
        if(b->pos==255){
            u16 off=OFFSETS[b-(Binding*)CACHE];
            emit65("lda #<.v");number65(off);emit65("\nldx #>.v");
            number65(off);emit65("\n");t=b->kind;goto done;
        }
        if(!b->pos){
            emit65("lda #<");id65(id);emit65("\nldx #>");id65(id);emit65("\n");
            t=b->kind;goto done;
        }
        emit65("tsx\ntxa\nclc\nadc #");number65(b->pos+temps+frame-128);emit65("\nldx #1\n");
        t=b->kind;goto done;
    }
    if(n->op==163){
        b=memberImpl(id);
        if(!outer)outer=b->kind;
        offset+=b->pos;
        if(n->extra){gen(n->l);t=outer;goto done;}
        id=n->l;goto again;
    }
    if(n->op==152||n->op==160){
        t=kindImpl(n->l);
        if(t>=24&&n->op==152){gen(n->l);t-=8;goto done;}
        if(t<3||t==7||(t>=8&&t<16)||t>=32)error65("bad pointer");
        if(n->op==160){gen(n->r);scale65(t);push65();}
        gen(n->l);
        if(n->op==160){pop65();emit65("clc\nadc $28\npha\ntxa\nadc $29\ntax\npla\n");}
        t=t>=16?t-8:t%2?1:2;goto done;
    }
    error65("lvalue");return 0;
done:
    if(outer){
        if(offset){
            emit65("clc\nadc #");number65(offset);
            emit65("\npha\ntxa\nadc #0\ntax\npla\n");
        }
        return outer;
    }
    return t;
}
PAGE_END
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
    if(recordArray(t))return;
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
    if(recordArray(t))error65("array store");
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
PAGE_C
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
    if(n->op==74){
        Ref next=threadList(&id,74);
        init65(id);
        while(next){init65(NODE(next).r);next=NODE(next).extra;}
        return;
    }
    if(n->op==15){init65(n->l);init65(n->r);return;}
    if(n->op==79){
        Ref target=n->l;
        if(NODE(target).op==56)target=NODE(target).l;
#ifdef GEN16
        NODE(id).op=149;NODE(id).l=target;
#ifdef PCC_SYM_OVERLAY
        treeDirty[(INFO->first+(id>>6))&3]=1;
#else
        dirty=1;
#endif
#else
        n->op=149;n->l=target;
#endif
        gen(id);
    }
}
PAGE_END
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
static PROC casesImpl(Ref id);
static PROC cases65(Ref id)
{
#ifdef GEN_PAGES
    u8 old=enterCode(3);
#endif
    casesImpl(id);
#ifdef GEN_PAGES
    leaveCode(old);
#endif
}
PAGE_C
static PROC casesImpl(Ref id)
{
    Ref parent=0,next;
    u8 op;
    u16 v;
down:
    if(id){
        op=NODE(id).op;
        switch(op){
        case 92:
            if(NODE(id).l)error65("case local");
            next=NODE(id).r;
            linkExpr(id,1,parent,238);parent=id;id=next;goto down;
        case 12:case 110:
            next=NODE(id).l;
            linkExpr(id,0,parent,op==12?236:237);parent=id;id=next;goto down;
        case 112:
            v=constant(NODE(id).l);
            emit65("cpx #");number65(v>>8);label65("\nbne .n",id,"\n");
            emit65("cmp #");number65(v&255);label65("\nbne .n",id,"\n");
            label65("jmp .k",id,"\n");label65(".n",id,":\n");break;
        case 113:
            if(otherwise)error65("default");
            otherwise=id;
        }
    }
up:
    if(!parent)return;
    op=NODE(parent).op;
    if(op==236||op==237){
        next=NODE(parent).l;linkExpr(parent,0,id,op);
        id=NODE(parent).r;linkExpr(parent,1,next,op+3);goto down;
    }
    next=NODE(parent).r;
    linkExpr(parent,1,id,op==238?92:op==239?12:110);
    id=parent;parent=next;goto up;
}
PAGE_END
/* Keep the recursive dispatcher within a 12 KiB native code bank.
 * These leaves run only after the operand addresses have been prepared. */
static PROC recordCopyImpl(Ref id,Ref r,Ref t);
static PROC recordCopy(Ref id,Ref r,Ref t)
{
#ifdef GEN_PAGES
    u8 old=enterCode(1);
#endif
    recordCopyImpl(id,r,t);
#ifdef GEN_PAGES
    leaveCode(old);
#endif
}
PAGE_A
static PROC recordCopyImpl(Ref id,Ref r,Ref t)
{
    if(address(r)!=t)error65("record type");
    pop65();
    emit65("sta $2a\nstx $2b\nldy #");number65(width[t-8]);
    label65("\n.cpy",id,":\n");emit65("dey\nlda ($2a),y\nsta ($28),y\ntya\n");
    label65("bne .cpy",id,"\n");emit65("lda $28\nldx $29\n");
}

PAGE_END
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
    uns=0;
    if(op==128||op==126||op==131){
        m=kind(l);
        uns=m==7||(op==126&&isAddress(m));
        if(op!=131){
            m=kind(r);
            if(m==7||(op==126&&isAddress(m)))uns=1;
        }
    }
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


/* Expression continuations live in the tree itself. The active child
 * reference is held in id; completed children restore their own link.
 * No 6502/C stack frame is allocated per arithmetic, unary or logical
 * operator. Left-first evaluation is permitted by C89 for arithmetic;
 * &&, || and ?: retain their mandated sequencing and short circuit.
 * Values on the *generated program's* stack remain an ABI constraint.
 */
static u8 expressionOp(u8 op)
{
    return op==105||
           (op>=126&&op<=138)||op==147||
           op==154||op==155||op==158;
}
static u8 scalarAssign(Ref id)
{
    u8 type=kind(NODE(id).l);
    return type<8||type>=16;
}
/* A direct single-word argument call has no live argument list.
 * Its argument can be evaluated through the same continuation chain. */
static u8 singleCall(Ref id)
{
    Ref l=NODE(id).l,r=NODE(id).r;
    return r&&NODE(r).op!=125&&NODE(l).op==164&&!lookup(l);
}
static PROC directCall(Ref id)
{
    emit65(".extern ");id65(id);emit65("\njsr ");id65(id);emit65("\n");
}
/* Call/argument-list continuations. The parent of a call occupies its
 * otherwise unused extra field, and argument-list links occupy the
 * child currently being evaluated. Original links and widths are
 * restored before returning to the expression walker. */
static u8 callStep(Ref *id,Ref *parent,u8 op)
{
    Ref n=*id,p=*parent,next,l,r;
    u8 bytes;
#ifndef GEN16
    if(op==181){
        next=NODE(n).r;
        if(next)linkExpr(n,1,p,246);
        else{next=NODE(n).l;linkExpr(n,0,p,247);}
        *parent=n;*id=next;return 1;
    }
    if(op==246){
        next=NODE(p).r;linkExpr(p,1,n,181);
        bytes=wideWords(NODE(p).extra);pushUpper(bytes);push65();
        *id=NODE(p).l;linkExpr(p,0,next,247);return 1;
    }
    if(op==247){
        next=NODE(p).l;linkExpr(p,0,n,181);
        emit65(".extern _w");number65(NODE(p).extra);
        emit65("\njsr _w");number65(NODE(p).extra);emit65("\n");
        if(NODE(p).r){
            bytes=2*wideWords(NODE(p).extra);
            while(bytes--){emit65("ply\n");temps--;}
        }
        *id=p;*parent=next;return 0;
    }
#endif
    if(op==161||op==162){
        next=NODE(n).r;
        linkExpr(n,2,p,241);*parent=n;*id=next;return 1;
    }
    if(op==125){
        next=NODE(n).r;
        linkExpr(n,1,p,243);*parent=n;*id=next;return 1;
    }
    if(op==243){
        next=NODE(p).r;linkExpr(p,1,n,125);
#ifndef GEN16
        pushUpper(NODE(p).extra);
#endif
        push65();*id=NODE(p).l;linkExpr(p,0,next,244);return 1;
    }
    if(op==244){
        next=NODE(p).l;linkExpr(p,0,n,125);
    }else{
        l=NODE(p).l;r=NODE(p).r;next=NODE(p).extra;
        if(op==241){
            if(NODE(l).op!=164||lookup(l)){
                push65();
                *id=NODE(l).op==152?NODE(l).l:l;
                linkExpr(p,2,next,245);return 1;
            }
            directCall(l);
        }else{
            restoreAX();helper("indcall");
        }
        /* Every argument list node contributes stacked words. The
         * leftmost argument was left in AX and needs no cleanup. */
        while(r&&NODE(r).op==125){
            bytes=2;
#ifndef GEN16
            if(NODE(r).extra==4)bytes=8;
            else if(NODE(r).extra>=2)bytes=4;
#endif
            while(bytes--){emit65("ply\n");temps--;}
            r=NODE(r).l;
        }
        linkExpr(p,2,0,NODE(p).r?162:161);
    }
    *id=p;*parent=next;return 0;
}
static PROC expressionImpl(Ref id);
static PROC expressions(Ref id)
{
#ifdef GEN_PAGES
    u8 old=enterCode(2);
#endif
    expressionImpl(id);
#ifdef GEN_PAGES
    leaveCode(old);
#endif
}
PAGE_B
static PROC expressionImpl(Ref id)
{
    Ref parent=0,next,l,extra;
    u8 op,left,right;
down:
    if(!id)goto up;
    op=NODE(id).op;
    if((op==149&&scalarAssign(id))||(op==162&&singleCall(id))){
        next=NODE(id).r;linkExpr(id,1,parent,op==149?233:234);
        parent=id;id=next;goto down;
    }
    if(op==125||op==161||op==162
#ifndef GEN16
       ||op==181
#endif
       ){
        callStep(&id,&parent,op);goto down;
    }
    if(expressionOp(op)){
        next=NODE(id).l;
        linkExpr(id,0,parent,op);
        parent=id;id=next;
        goto down;
    }
    gen(id);
up:
    if(!parent)return;
    op=NODE(parent).op;
    if(op>=241&&op<=247){
        if(callStep(&id,&parent,op))goto down;
        goto up;
    }
    if(op==234){
        next=NODE(parent).r;linkExpr(parent,1,id,162);
        directCall(NODE(parent).l);
    }else if(op==233){
        next=NODE(parent).r;linkExpr(parent,1,id,149);
        push65();left=addressImpl(NODE(parent).l);
        restoreAX();write65(left);
    }else if(op==220){ /* conditional: false branch complete */
        next=NODE(parent).extra;
        linkExpr(parent,2,id,147);
        label65(".z",parent,":\n");
    }else if(op<190){ /* left or sole operand complete */
        next=NODE(parent).l;
        linkExpr(parent,0,id,op);
        extra=NODE(parent).extra;
        if(op==105)ret65();
        else if(op==154){
            push65();literal65(0);pop65();
            binary65(op,id,0,0,extra);
        }else if(op==155)helper(extra=='!'?"not16":"inv16");
        else if(op==158){if(extra==1)emit65("ldx #0\n");}
        else{
            if(op==137||op==138||op==147){
                branchFalse(parent);
                if(op==138){
                    literal65(1);
                    label65("jmp .z",parent,"\n");
                    label65(".f",parent,":\n");
                }
            }else if(op!=127)push65();
            id=NODE(parent).r;
            linkExpr(parent,1,next,op==127?232:op+64);
            goto down;
        }
    }else{ /* right operand complete */
        if(op==232)op=127;
        else op-=64;
        next=NODE(parent).r;
        linkExpr(parent,1,id,op);
        if(op==127)goto complete;
        if(op==147){
            label65("jmp .z",parent,"\n");
            label65(".f",parent,":\n");
            id=NODE(parent).extra;
            linkExpr(parent,2,next,220);
            goto down;
        }
        if(op==137||op==138){
            if(op==137){
                label65("jmp .z",parent,"\n");
                label65(".f",parent,":\n");
                literal65(0);
            }
            label65(".z",parent,":\n");
            helper("not16");helper("not16");
        }else{
            l=NODE(parent).l;
            extra=NODE(parent).extra;
            if(op==129||op==130){
                left=kindImpl(l);right=kindImpl(id);
                linkExpr(parent,2,
                    resultKind(op,left,right),op);
                if(op==129&&!isAddress(left)&&isAddress(right)){
                    /* AX is the pointer, stacked value is the index. */
                    pop65();push65();
                    emit65("lda $28\nldx $29\n");
                    scale65(right);pop65();
                    goto combine;
                }
                if(op==130&&isAddress(left)&&isAddress(right)){
                    restoreAX();binary65(op,l,id,0,extra);
                    if(left==4||left==6||left>=16){
                        push65();
                        literal65(left>=16&&left<24?width[left-16]:2);
                        restoreAX();helper("div16");
                    }
                    goto complete;
                }
                scale65(left);
            }
            restoreAX();
combine:
            binary65(op,l,id,0,extra);
        }
    }
complete:
    id=parent;parent=next;goto up;
}

PAGE_END
static PROC genLeaf(id)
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
    Ref m,t;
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
    if(expressionOp(op)||(op==149&&scalarAssign(id))||op==161||op==162
#ifndef GEN16
       ||op==181
#endif
       ){expressions(id);return;}
#ifdef GEN16
    if(++depth65>25)error65("recursive gen stack");
#else
    if(++depth65>20)error65("recursive gen stack");
#endif
    switch(op){

    case 188:break; /* prototype has no emitted storage */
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
    case 106:label65("jmp .k",l,"\n");break;
    case 102:case 103:
        t=op==102?breakId:loopId;
        if(!t)error65("loop");
        for(m=frame;m>(op==102?breakFrame:loopFrame);m--)emit65("ply\n");
        label65(op==102?"jmp .f":"jmp .c",t,"\n");break;
    case 157:
        t=kind(l);
        if(NODE(l).op==167)string65(l,1);
        else if(NODE(l).op==163)literal65(member(l)->size);
        else literal65(NODE(l).op==164?lookup(l)->size:t==1?1:(t>=8&&t<16)?width[t-8]:2);
        break;
    case 149:case 139:case 140:case 141:case 142:case 143:case 144:case 145:case 146:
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
        emit65(EXTRA65=='+'?"clc\nadc #":"sec\nsbc #");number65(t>=16&&t<24?width[t-16]:(t==4||t==6||(t>=24&&t<32))?2:1);
        emit65(EXTRA65=='+'?"\npha\ntxa\nadc #0\ntax\npla\n":"\npha\ntxa\nsbc #0\ntax\npla\n");
        store65(t);
        if(op==151)emit65("lda $2c\nldx $2d\n");
        break;
    case 104:literal65(0);ret65();break;
    case 164:case 152:case 160:case 163:t=address(id);fetch65(t);break;
    case 153:if(address(l)>=32)error65("bit address");break;
    case 159:
        t=recordType(EXTRA65);
        literal65(t>=8&&t<16?width[t-8]:t==1?1:2);break;
    case 180:case 165:literal65(constant(id));break;
    case 167:string65(id,0);break;
arithmetic:
        binary65(op,l,r,t,EXTRA65);
        break;
    default:error65("tree");
    }
#undef EXTRA65
    depth65--;
}
/* Instructions have an explicit continuation stack. Most functions never
 * leave the resident window; spill complete windows only when full.
 * A recursive expression call can enter gen(), but not this statement
 * traversal: all statement children are scheduled here. */
typedef struct {
    Ref id,previousLoop,previousBreak;
    u16 names;
    u8 phase,frame,previousLF,previousBF;
} Control;
#define CONTROL_WINDOW 12
static Control controlStack[CONTROL_WINDOW];
static u8 controlUsed;
static u16 controlBytes;
#ifdef HOST
static FILE *controlFile;
#else
static u16 controlIno;
#define CONTROL_PATH "/tmp/.pca.ctl"
#endif
static void controlClose(void)
{
#ifdef HOST
    if(controlFile)fclose(controlFile);
    controlFile=0;
#else
    if(controlIno)vol->unlink(CONTROL_PATH,0);
    controlIno=0;
#endif
    controlUsed=0;controlBytes=0;
}
PAGE_C
static void controlIO(u8 writing)
{
    u16 n=sizeof(controlStack);
#ifdef HOST
    if(!controlFile)controlFile=tmpfile();
    if(!controlFile||fseek(controlFile,controlBytes,SEEK_SET)||
       (writing?fwrite(controlStack,1,n,controlFile):fread(controlStack,1,n,controlFile))!=n)
        error65("control stack I/O");
#else
    if(!controlIno){
        if(!writing||vol->find(CONTROL_PATH))error65("control scratch");
        controlIno=vol->create(CONTROL_PATH,0);
        if(!controlIno)error65("control scratch");
    }
    if((writing?vol->write(controlIno,controlBytes,controlStack,n):
        vol->read(controlIno,controlBytes,controlStack,n))!=n)error65("control stack I/O");
#endif
}
static void controlPush(Control *c)
{
    if(controlUsed==CONTROL_WINDOW){
        if(controlBytes>65535u-sizeof(controlStack))error65("control scratch full");
        controlIO(1);controlBytes+=sizeof(controlStack);controlUsed=0;
    }
    memcpy(controlStack+controlUsed++,c,sizeof(Control));
}
static void controlPop(Control *c)
{
    if(!controlUsed){
        controlBytes-=sizeof(controlStack);controlIO(0);controlUsed=CONTROL_WINDOW;
    }
    memcpy(c,controlStack+--controlUsed,sizeof(Control));
    if(!controlUsed&&controlBytes){
        controlBytes-=sizeof(controlStack);controlIO(0);controlUsed=CONTROL_WINDOW;
    }
}
static void controlRun(Ref id)
{
    Control c;
    Ref l,r,m,extra;
    u8 op;
    u16 base=controlBytes;
    u8 used=controlUsed;
down:
    if(!id)goto up;
    op=NODE(id).op;l=NODE(id).l;r=NODE(id).r;extra=NODE(id).extra;
    c.id=id;c.phase=0;
    switch(op){
    case 1:case 12:
        /* Thread the left spine: one continuation for a long list. */
        c.id=threadList(&id,op);
        controlPush(&c);goto down;
    case 9:bind65(l,2,1);id=r;goto down;
    case 110:label65(".k",l,":\n");id=r;goto down;
#ifndef GEN16
    case 184:
        controlPush(&c);id=l;goto down;
#endif
    case 92:
        if(!l){id=r;goto down;}
        c.frame=frame;c.names=nv;
        bind65(l,0,2);init65(l);
        controlPush(&c);id=r;goto down;
    case 96:case 97:
        gen(l);branchFalse(id);
        controlPush(&c);id=r;goto down;
    case 101:
        c.previousBreak=breakId;c.previousBF=breakFrame;
        breakId=id;breakFrame=frame;
        gen(l);otherwise=0;cases65(r);
        if(otherwise)label65("jmp .k",otherwise,"\n");
        else label65("jmp .f",id,"\n");
        controlPush(&c);id=r;goto down;
    case 98:case 99:case 100:
        c.previousBreak=breakId;c.previousBF=breakFrame;
        c.previousLoop=loopId;c.previousLF=loopFrame;
        breakId=loopId=id;breakFrame=loopFrame=frame;
        if(op==100)gen(NODE(l).l);
        label65(".w",id,":\n");
        if(op!=99){
            m=op==98?l:NODE(l).r;
            if(m){gen(m);branchFalse(id);}
        }
        controlPush(&c);id=op==99?l:op==98?r:extra;goto down;
    default:
        genLeaf(id);
    }
up:
    if(controlBytes==base&&controlUsed==used)return;
    controlPop(&c);id=c.id;
    op=NODE(id).op;l=NODE(id).l;r=NODE(id).r;
    switch(op){
    case 1:case 12:
        /* The next link is in extra. No node needs a C stack frame. */
        c.id=NODE(id).extra;
        if(c.id)controlPush(&c);
        id=r;goto down;
    case 96:case 97:
        if(op==97&&!c.phase){
            label65("jmp .z",id,"\n");label65(".f",id,":\n");
            c.phase=1;controlPush(&c);id=NODE(id).extra;goto down;
        }
        label65(op==96?".f":".z",id,":\n");break;
    case 98:case 99:case 100:
        label65(".c",id,":\n");
        if(op==100)gen(r);
        if(op==99){gen(r);branchFalse(id);}
        label65("jmp .w",id,"\n");label65(".f",id,":\n");
        loopId=c.previousLoop;loopFrame=c.previousLF;
        /* fall through to restore the enclosing break target */
        breakId=c.previousBreak;breakFrame=c.previousBF;break;
    case 101:
        label65(".f",id,":\n");breakId=c.previousBreak;breakFrame=c.previousBF;break;
    case 92:
#ifndef GEN16
        if(NODE(0).r&&id==NODE(1).r)break;
#endif
        while(frame>c.frame){emit65("ply\n");frame--;}
        trimNames(c.names);break;
#ifndef GEN16
    case 184:if(r){literal65(0);ret65();}break;
#endif
    }
    goto up;
}
PAGE_END
static PROC gen(id)
Ref id;
{
    u8 op;
    if(!id)return;
    op=NODE(id).op;
    if(op==1||op==9||op==12||(op>=96&&op<=101)||op==92||op==110||op==184){
#ifdef GEN_PAGES
        u8 old=enterCode(3);
#endif
        controlRun(id);
#ifdef GEN_PAGES
        leaveCode(old);
#endif
    }else genLeaf(id);
}

#ifdef HOST
int generate65(text)
char *text;
{
    sourceText=text;
    if(setjmp(errors)){controlClose();return 1;}
    gen(IRROOT);controlClose();fputs(outputText,stdout);return 0;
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
#ifdef GEN16
    if(argc!=3||!INFO->root||INFO->root>INFO->count)return 1;
#ifdef PCC_SYM_OVERLAY
    memset(treeTags,255,sizeof(treeTags));
#else
    oldPage=255;
#endif
#else
    if(argc!=3||IRMAGIC!=153)return 1;
#endif
#if defined(__PCC65__) || defined(SCRATCH_HEADS)
    memset(heads,0,256);
#endif
#ifndef PCC_SYM_OVERLAY
    allocated=1;
#ifdef X80_SYMBOL_ARENA
    symbolLimit=127;
    if(STORE->count<STORE->ram)symbolLimit+=STORE->ram-STORE->count;
    if(symbolLimit>255)symbolLimit=255;
    symbolLimit<<=6;
#endif
#endif
    if(setjmp(errors)){controlClose();closeNames();freePages();if(saved)vol->unlink(dest,0);return 1;}

    IRMAGIC=0;
#ifdef __PCC65__
    /* flush65 runs in a different overlay. Keep the destination in
     * resident memory for the entire lifetime of the output stream. */
    dest=*option=='S'?argv[2]:asmPath;
#else
    dest=*option=='S'?argv[2]:"/tmp/.pcc.s";
#endif
#ifdef GEN16
#ifdef PCC_SYM_OVERLAY
    /* The parser appends external definitions in source order. The
     * opcodes 5,6,8 occur only for external definitions, never blocks.
     * Linear traversal avoids reversing the on-disk top-level list. */
    {Ref k;u8 op;for(k=7;k<=INFO->count;k++){
        op=NODE(k).op;if(op==5||op==6||op==8)gen(k);
    }}
#else
    gen(INFO->root);
#endif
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
    controlClose();closeNames();
    if(length65)flush65(length65);
    freePages();
    if(!saved)error65("output");
    if(*option!='S'){
        strcpy(cmd,*option=='c'?"-o ":*option=='3'?"-3 ":"-P ");
        strcat(cmd,argv[2]);strcat(cmd," -T /tmp/.pcc.s");
        strcpy(os->arguments,cmd);os->command="/bin/as";os->monitor->m->refresh=7;
    }
    return 0;
}
#endif
