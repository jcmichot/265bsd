/* Scalar COMMON and named SAVE. Assign a unique global storage key
 * to each SAVE variable and to each ordinal in a COMMON block.
 * Reuse the key across program units, even if local names differ.
 * The hidden name preserves the original first letter for IMPLICIT.
 * A later IR/C pass emits actual global storage, not copy-in/copy-out.
 */
#include "passio.h"
#include "v7tokens.h"
#ifdef F77_X80
#include "fartable.h"
#endif
#define MAXTOK 480
#define LIMIT 1024
#define SAVED 1
#define COMMON 2
#define INITIAL 4
#define ALIAS 8
typedef struct {char name[7];unsigned int key,next;unsigned char flags,negative;char value[11];} Local;
typedef struct {char block[7];unsigned int ordinal,key,next,unit,length;} Shared;
#ifdef F77_X80
static FarTable locals,common;
static unsigned char localmap[64],commonmap[40];
static Local *local_at(unsigned int i){return (Local*)table_at(&locals,i);}
static Local *local_write(unsigned int i){return (Local*)table_write(&locals,i);}
static Shared *common_at(unsigned int i){return (Shared*)table_at(&common,i);}
static Shared *common_write(unsigned int i){return (Shared*)table_write(&common,i);}
#else
static Local local_records[LIMIT];
static Shared common_records[LIMIT];
#define local_at(i) (&local_records[i])
#define local_write(i) (&local_records[i])
#define common_at(i) (&common_records[i])
#define common_write(i) (&common_records[i])
#endif
static PassInput share_in;
static PassOutput share_out;
static unsigned char raw[1800];
static unsigned int at[MAXTOK],nt,used;
static unsigned int local_buckets[64],common_buckets[64],nl,nc,unit,next_key,guardkey,first_slot;
static unsigned char mainunit,blockunit,blocks,blockid;
static unsigned int tok(unsigned int i){return i<nt?raw[at[i]]:0;}
static char *val(unsigned int i){return (char*)raw+at[i]+2;}
static unsigned long tok_position(void){return share_in.offset-share_in.count+share_in.cursor;}
static void seek_to(unsigned long p){in_seek(&share_in,p);}
static int read_stmt(void)
{
    int c,n,j,b;
    nt=used=0;
    do{
        c=in_byte(&share_in);n=in_byte(&share_in);
        if(c<0||c>95||n<0||n>10||nt==MAXTOK||used+n+3>sizeof(raw))return 0;
        at[nt++]=used;raw[used++]=c;raw[used++]=n;
        for(j=0;j<n;j++){b=in_byte(&share_in);if(b<0)return 0;raw[used++]=b;}
        raw[used++]=0;
    }while(c&&c!=SEOS);
    return 1;
}
static int t(unsigned char c,const char *s)
{
    unsigned char n=strlen(s);
    return out_byte(&share_out,c)&&out_byte(&share_out,n)&&out_bytes(&share_out,s,n);
}
static int orig(unsigned int i)
{
    unsigned int p=at[i];
    return out_bytes(&share_out,(char*)raw+p,raw[p+1]+2);
}
static unsigned char hash(const char *s)
{
    unsigned char h=0;
    while(*s)h=(h<<3)^h^*s++;
    return h&63;
}
static int local_find(const char *s)
{
    unsigned int i=local_buckets[hash(s)];
    Local *p;
    while(i!=65535u){
        p=local_at(i);if(!strcmp(p->name,s))return i;i=p->next;
    }
    return -1;
}
static unsigned int key_new(void)
{
    return next_key<9994?++next_key:0;
}
static int local_add(const char *s,unsigned int key,unsigned char flags)
{
    unsigned char h=hash(s);
    Local *p;
    if(!key||nl==LIMIT||local_find(s)>=0||strlen(s)>6)return 0;
    p=local_write(nl);memset(p,0,sizeof(*p));strcpy(p->name,s);p->key=key;p->flags=flags;
    p->next=local_buckets[h];local_buckets[h]=nl++;
    return 1;
}
static unsigned int common_key(const char *block,unsigned int ordinal)
{
    unsigned char h=(hash(block)^ordinal)&63;
    unsigned int i=common_buckets[h];
    Shared *p;
    while(i!=65535u){
        p=common_at(i);
        if(p->ordinal==ordinal&&!strcmp(p->block,block)){
            /* A repeated block declaration within the same unit is not
             * supported yet; never alias its new members to earlier ones. */
            if(p->unit==unit)return 0;
            p=common_write(i);p->unit=unit;if(ordinal==1)first_slot=i;return p->key;
        }
        i=p->next;
    }
    if(nc==LIMIT)return 0;
    p=common_write(nc);memset(p,0,sizeof(*p));strcpy(p->block,block);
    if(ordinal==1)first_slot=nc;
    p->ordinal=ordinal;p->unit=unit;p->key=key_new();
    p->next=common_buckets[h];common_buckets[h]=nc++;
    return p->key;
}
/* One or more scalar members, one named or blank block per statement.
 * Empty SAVE (all locals), saved COMMON blocks and array storage are
 * intentionally rejected in this implementation. */
static int specification(void)
{
    unsigned int i=2,ordinal=1,key;
    int k;
    Local *p;
    unsigned char iscommon=tok(1)==SCOMMON;
    char block[7]="";
    if(strcmp(val(0),"00000"))return 0;
    if(iscommon&&tok(i)==SSLASH){
        ++i;
        if(tok(i)==SNAME)strcpy(block,val(i++));
        if(tok(i++)!=SSLASH)return 0;
    }
    for(;;){
        if(tok(i)!=SNAME)return 0;
        k=local_find(val(i));
        if(k>=0){
            p=local_write(k);
            if(iscommon||p->flags&(SAVED|COMMON))return 0;
            p->flags|=SAVED;
        }else{
            key=iscommon?common_key(block,ordinal++):key_new();
            if(!local_add(val(i),key,iscommon?COMMON:SAVED))return 0;
        }
        ++i;
        if(tok(i)==SEOS){
            if(iscommon&&*block){
                Shared *first=common_write(first_slot);
                if(first->length&&first->length!=ordinal-1)return 0;
                first->length=ordinal-1;
            }
            return 1;
        }
        if(tok(i++)!=SCOMMA)return 0;
    }
}
/* Scalar storage association of same-type variables. If a group
 * already names a COMMON/SAVE cell, aliases use that cell. Merging
 * two different existing cells or array-element equivalence is
 * intentionally outside this subset. */
static int equivalence(void)
{
    unsigned int i=2,j,k,key;
    int id;
    unsigned char flags;
    Local *p;
    if(strcmp(val(0),"00000"))return 0;
    for(;;){
        if(tok(i++)!=SLPAR)return 0;
        j=i;key=0;flags=ALIAS;k=0;
        for(;;){
            if(tok(i)!=SNAME)return 0;
            id=local_find(val(i++));++k;
            if(id>=0){
                p=local_at(id);
                if(key&&key!=p->key)return 0;
                key=p->key;flags|=p->flags&COMMON;
            }
            if(tok(i)==SRPAR)break;
            if(tok(i++)!=SCOMMA)return 0;
        }
        if(k<2)return 0;
        if(!key)key=key_new();
        for(;j<i;j+=2){
            if(local_find(val(j))<0&&!local_add(val(j),key,flags))return 0;
        }
        ++i;
        if(tok(i)==SEOS)return 1;
        if(tok(i++)!=SCOMMA)return 0;
    }
}
/* Local DATA has static lifetime. A hidden INTEGER guard is zero
 * initialized by the loader and permits the initializers only on the
 * first invocation. COMMON DATA belongs in BLOCK DATA and is rejected. */
static int data_stmt(void)
{
    unsigned int i=2,j,key;
    int k;
    Local *p;
    unsigned char neg;
    if(strcmp(val(0),"00000"))return 0;
    for(;;){
        if(tok(i)!=SNAME)return 0;
        k=local_find(val(i));
        if(k<0){
            if(blockunit)return 0;
            if(!local_add(val(i),key_new(),0))return 0;
            k=nl-1;
        }
        ++i;
        if(tok(i++)!=SSLASH)return 0;
        neg=tok(i)==SMINUS;
        if(neg||tok(i)==SPLUS)++i;
        if(tok(i)!=SICON&&tok(i)!=SRCON&&tok(i)!=SDCON)return 0;
        key=local_at(k)->key;
        for(j=0;j<nl;j++){
            p=local_at(j);
            if(p->key==key&&(p->flags&INITIAL))return 0;
        }
        p=local_write(k);
        if((p->flags&INITIAL)||!!(p->flags&COMMON)!=!!blockunit)return 0;
        p->flags|=INITIAL;p->negative=neg|((tok(i)-SICON)<<1);strcpy(p->value,val(i++));
        if(tok(i++)!=SSLASH)return 0;
        if(!guardkey){guardkey=key_new();if(!guardkey)return 0;}
        if(tok(i)==SEOS)return 1;
        if(tok(i++)!=SCOMMA)return 0;
    }
}
static void internal_name(char *name,char first,unsigned int key)
{
    unsigned char j;
    name[0]=first;name[1]='$';name[6]=0;
    for(j=6;j>2;){name[--j]='0'+key%10;key/=10;}
}
static int start_stmt(unsigned char c){return t(SLABEL,"00000")&&t(c,"");}
static int emit_initializers(void)
{
    unsigned int i;
    char guard[7],name[7];
    Local p;
    if(!guardkey)return 1;
    internal_name(guard,'I',guardkey);
    if(!start_stmt(SINTEGER)||!t(SNAME,guard)||!t(SEOS,"")||
       !start_stmt(SLOGIF)||!t(SLPAR,"")||!t(SNAME,guard)||!t(SEQ,"")||
       !t(SICON,"0")||!t(SRPAR,"")||!t(STHEN,"")||!t(SEOS,""))return 0;
    for(i=0;i<nl;i++){
        p=*local_at(i);
        if(!(p.flags&INITIAL))continue;
        internal_name(name,p.name[0],p.key);
        if(!start_stmt(SLET)||!t(SNAME,name)||!t(SEQUALS,"")||
           ((p.negative&1)&&!t(SMINUS,""))||!t(SICON+(p.negative>>1),p.value)||!t(SEOS,""))return 0;
    }
    return start_stmt(SLET)&&t(SNAME,guard)&&t(SEQUALS,"")&&t(SICON,"1")&&
        t(SEOS,"")&&start_stmt(SENDIF)&&t(SEOS,"");
}
static int is_header(void)
{
    unsigned int c=tok(1);
    return c==SBLOCK||c==SPROGRAM||c==SSUBROUTINE||c==SFUNCTION||
        ((c==SINTEGER||c==SREAL||c==SDOUBLE||c==SLOGICAL)&&
         (tok(2)==SFUNCTION||(tok(2)==SSTAR&&tok(4)==SFUNCTION)));
}
static int is_spec(void)
{
    unsigned int c=tok(1);
    return c==SINTEGER||c==SREAL||c==SDOUBLE||c==SLOGICAL||
        c==SDIMENSION||c==SIMPLICIT||c==SPARAM||c==SDATA;
}
static int block_name(unsigned int id)
{
    char name[7];
    name[0]='Z';name[1]='$';name[2]='B';name[3]='0';
    name[4]='0'+id/10;name[5]='0'+id%10;name[6]=0;
    return t(SNAME,name);
}
static int block_calls(void)
{
    unsigned int id;
    for(id=1;id<=blocks;id++)
        if(!start_stmt(SCALL)||!block_name(id)||!t(SEOS,""))return 0;
    return 1;
}
static int copy_stmt(void)
{
    unsigned int i,key;
    int k;
    char name[7];
    if(tok(1)==SBLOCK)return start_stmt(SSUBROUTINE)&&block_name(blockid)&&t(SEOS,"");
    if(tok(1)==SCOMMON||tok(1)==SSAVE||tok(1)==SEQUIV||(!mainunit&&tok(1)==SDATA))return 1;
    for(i=0;i<nt;i++){
        if(tok(i)==SNAME&&tok(1)!=SIMPLICIT&&(k=local_find(val(i)))>=0){
            if(is_header()||tok(1)==SPARAM||(tok(1)==SCALL&&i==2))return 0;
            key=local_at(k)->key;
            internal_name(name,val(i)[0],key);
            if(!t(SNAME,name))return 0;
        }else if(!orig(i))return 0;
    }
    return 1;
}
static int normalize(void)
{
    unsigned int i,c;
    unsigned long start,finish;
    int started;
    for(i=0;i<4;i++)if(in_byte(&share_in)!="F7T1"[i])return 0;
    if(!out_bytes(&share_out,"F7T1",4))return 0;
    /* Count all BLOCK DATA units before emitting main's initializer calls. */
    while(read_stmt()&&tok(0)){
        if(tok(1)==SBLOCK){
            if(++blocks>99||strcmp(val(0),"00000")||
               (tok(2)!=SEOS&&(tok(2)!=SNAME||tok(3)!=SEOS)))return 0;
        }
    }
    if(tok(0))return 0;
    seek_to(4);
    for(i=0;i<64;i++)common_buckets[i]=65535u;
    for(;;){
        start=tok_position();
        if(!read_stmt())return 0;
        if(!tok(0))return orig(0)&&in_byte(&share_in)==-1;
        nl=0;guardkey=0;started=0;++unit;
        mainunit=!is_header()||tok(1)==SPROGRAM;
        blockunit=tok(1)==SBLOCK;if(blockunit)++blockid;
        for(i=0;i<64;i++)local_buckets[i]=65535u;
        for(;;){
            if(tok(0)!=SLABEL)return 0;
            c=tok(1);
            if(c==SCOMMON||c==SSAVE){if(started||!specification())return 0;}
            else if(c==SEQUIV){if(started||!equivalence())return 0;}
            else if(c==SDATA&&!mainunit){if(started||!data_stmt())return 0;}
            else if(c==SEND)break;
            else if(!is_spec()&&!is_header()){if(blockunit)return 0;started=1;}
            if(!read_stmt())return 0;
        }
        finish=tok_position();seek_to(start);started=0;
        do{
            if(!read_stmt())return 0;
            c=tok(1);
            if(!started&&!is_header()&&!is_spec()&&c!=SCOMMON&&c!=SSAVE&&c!=SEQUIV){
                started=1;
                if(!emit_initializers()||(mainunit&&!block_calls()))return 0;
            }
            if(!copy_stmt())return 0;
        }while(tok_position()<finish);
    }
}
#ifdef F77_X80
int program(int argc,char **argv)
#else
int main(int argc,char **argv)
#endif
{
    volatile int ok=0;
#ifdef NATIVE_PIPE
    char route=0;
    if(argc==4 && (argv[argc-1][0]=='+'||argv[argc-1][0]=='=')&&!argv[argc-1][1])
        route=argv[--argc][0];
#endif
    if(argc!=3)return pass_error("usage: f77share tokens normalized");
    if(!in_open(&share_in,argv[1]))return pass_error("f77share: input");
    if(!out_open(&share_out,argv[2])){in_close(&share_in);return pass_error("f77share: output");}
#ifdef F77_X80
    fastinit();table_cache=fastalloc(512);
    if(table_cache&&!vol->find("/tmp/f7share")&&!vol->find("/tmp/f7common")){
        farinit(1);
        table_open(&locals,"/tmp/f7share",sizeof(Local),localmap,sizeof(localmap));
        table_open(&common,"/tmp/f7common",sizeof(Shared),commonmap,sizeof(commonmap));
        if(!setjmp(table_trap))ok=normalize();
        table_close(&locals);table_close(&common);
    }
#else
    ok=normalize();
#endif
    in_close(&share_in);
    if(!out_end(&share_out,ok))return pass_error("f77share: unsupported storage declaration");
    pass_ok("F77SHARE OK");
#ifdef NATIVE_PIPE
    if(route){
        return next_pass("/lib/f77skip","-scan 8");
    }
#endif
    return 0;
}
