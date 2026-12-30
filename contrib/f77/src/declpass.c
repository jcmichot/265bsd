/* Normalize specification statements before the V7 grammar pass.
 * Scan one program unit twice; only its paged name records survive the
 * first scan. No complete source or program is kept in resident memory.
 * Output is ordinary F7T1, with explicit canonical type declarations.
 * Unsupported specification semantics fail closed. */
#include "passio.h"
#include "v7tokens.h"
#ifdef F77_X80
#include "fartable.h"
#endif
#define LIMIT 1024
#define MAXTOK 480
#define DECL 1
#define PARAM 2
#define INIT 4
#define FORMAL 8
#define RESULT 16
#define DIMS 32
typedef struct {
    char name[7];
    unsigned char type, flags, rank;
    unsigned int dim[7],next;
    char value[11];
    unsigned char negative;
} Entry;
#ifdef F77_X80
static FarTable names;
static unsigned char namepages[96];
static Entry *entry(unsigned int i){return (Entry*)table_at(&names,i);}
static Entry *write_entry(unsigned int i){return (Entry*)table_write(&names,i);}
#else
static Entry records[LIMIT];
#define entry(i) (&records[i])
#define write_entry(i) (&records[i])
#endif
static PassInput input;
static PassOutput declout;
static unsigned char raw[1800];
static unsigned int at[MAXTOK],nt,used,nn;
static unsigned int bucket[32];
static unsigned char implicit[26],mainunit;
static unsigned int tokcode(unsigned int i){return i<nt?raw[at[i]]:0;}
static char *tokstr(unsigned int i){return (char*)raw+at[i]+2;}
static unsigned long decl_position(void){return input.offset-input.count+input.cursor;}
static void rewind_to(unsigned long p){in_seek(&input,p);}
static int read_stmt(void)
{
    int c,n,j,b;
    nt=used=0;
    do{
        c=in_byte(&input);n=in_byte(&input);
        if(c<0||c>95||n<0||n>10||nt==MAXTOK||used+n+3>sizeof(raw))return 0;
        at[nt++]=used;raw[used++]=c;raw[used++]=n;
        for(j=0;j<n;j++){b=in_byte(&input);if(b<0)return 0;raw[used++]=b;}
        raw[used++]=0;
    }while(c&&c!=SEOS);
    return 1;
}
static int decl_emit(unsigned char c,const char *s)
{
    unsigned char n=strlen(s);
    return out_byte(&declout,c)&&out_byte(&declout,n)&&out_bytes(&declout,s,n);
}
static int original(unsigned int i)
{
    unsigned int p=at[i];
    return out_bytes(&declout,(char*)raw+p,raw[p+1]+2);
}
static int decl_start(unsigned char c){return decl_emit(SLABEL,"00000")&&decl_emit(c,"");}
static int decl_end(void){return decl_emit(SEOS,"");}
static unsigned char hash(const char *s)
{
    unsigned char h=0;
    while(*s)h=(h<<3)^h^*s++;
    return h&31;
}
static int lookup(const char *s,int create)
{
    unsigned char h=hash(s);
    unsigned int i=bucket[h];
    Entry *e;
    while(i!=65535u){e=entry(i);if(!strcmp(e->name,s))return i;i=e->next;}
    if(!create||nn==LIMIT||!*s||strlen(s)>6||*s<'A'||*s>'Z')return -1;
    e=write_entry(nn);memset(e,0,sizeof(*e));strcpy(e->name,s);
    /* Hidden control temporaries cannot collide with source identifiers. */
    if(s[0]=='Z'&&s[1]=='$'&&(s[2]=='A'||s[2]=='I'))e->type=4;
    e->next=bucket[h];bucket[h]=nn;
    return nn++;
}
static unsigned char typecode(unsigned int c)
{
    return c==SINTEGER?4:c==SREAL?5:c==SDOUBLE?8:c==SLOGICAL?3:0;
}
static int spec(unsigned int c)
{
    return typecode(c)||c==SDIMENSION||c==SIMPLICIT||c==SPARAM||c==SDATA;
}
static int read_extent(const char *s,unsigned int *n)
{
    unsigned int v=0;
    if(!*s)return 0;
    while(*s){if(*s<'0'||*s>'9'||v>1024)return 0;v=v*10+*s++-'0';}
    if(!v||v>1024)return 0;
    *n=v;return 1;
}
/* Integer literal parameters can also serve as later array extents. */
static int extent(unsigned int i,unsigned int *v)
{
    int k;
    Entry *e;
    if(tokcode(i)==SICON)return read_extent(tokstr(i),v);
    if(tokcode(i)!=SNAME||(k=lookup(tokstr(i),0))<0)return 0;
    e=entry(k);
    return (e->flags&PARAM)&&!e->negative&&read_extent(e->value,v);
}
static int declaration(void)
{
    unsigned int i=2,n,total;
    unsigned char t=typecode(tokcode(1)),rank;
    int k;
    Entry *e;
    if(t&&tokcode(i)==SSTAR){
        if(t!=4||tokcode(i+1)!=SICON||strcmp(tokstr(i+1),"2"))return 0;
        t=2;i+=2;
    }
    for(;;){
        if(tokcode(i)!=SNAME||(k=lookup(tokstr(i++),1))<0)return 0;
        e=write_entry(k);
        if(t){
            if(e->flags&RESULT)return 0;
            /* Same-initial scalar aliases share one hidden name.
             * Equal explicit type declarations then describe one cell. */
            if((e->flags&DECL)&&(e->type!=t||e->name[1]!='$'||e->name[2]<'0'||e->name[2]>'9'))return 0;
            e->type=t;e->flags|=DECL;
        }
        if(tokcode(i)==SLPAR){
            if(e->flags&(DIMS|FORMAL|PARAM|RESULT|INIT))return 0;
            ++i;rank=0;total=1;
            for(;;){
                if(rank==7||!extent(i++,&n)||n>1024/total)return 0;
                total*=n;e=write_entry(k);e->dim[rank++]=n;
                if(tokcode(i)!=SCOMMA)break;
                ++i;
            }
            if(tokcode(i++)!=SRPAR)return 0;
            e=write_entry(k);e->rank=rank;e->flags|=DIMS;
        }else if(!t)return 0;
        if(tokcode(i)==SEOS)return 1;
        if(tokcode(i++)!=SCOMMA)return 0;
    }
}
static int implicit_stmt(void)
{
    unsigned int i=2;
    unsigned char t,a,b,j;
    for(;;){
        t=typecode(tokcode(i++));
        if(!t||tokcode(i++)!=SLPAR)return 0;
        for(;;){
            if(tokcode(i)!=SNAME||strlen(tokstr(i))!=1)return 0;
            a=b=*tokstr(i++)-'A';
            if(tokcode(i)==SMINUS){
                ++i;if(tokcode(i)!=SNAME||strlen(tokstr(i))!=1)return 0;
                b=*tokstr(i++)-'A';
            }
            if(a>25||b>25||a>b)return 0;
            for(j=a;j<=b;j++)implicit[j]=t;
            if(tokcode(i)!=SCOMMA)break;
            ++i;
        }
        if(tokcode(i++)!=SRPAR)return 0;
        if(tokcode(i)==SEOS)return 1;
        if(tokcode(i++)!=SCOMMA)return 0;
    }
}
/* Scalar integer constants only. DATA is restricted to the main unit,
 * where initialization at entry has exactly one execution. */
static int constants(int parameter)
{
    unsigned int i=2;
    unsigned char negative;
    int k;
    Entry *e;
    if(parameter&&tokcode(i++)!=SLPAR)return 0;
    if(!parameter&&!mainunit)return 0;
    for(;;){
        if(tokcode(i)!=SNAME||(k=lookup(tokstr(i++),1))<0)return 0;
        if(tokcode(i++)!=(parameter?SEQUALS:SSLASH))return 0;
        negative=tokcode(i)==SMINUS;
        if(negative||tokcode(i)==SPLUS)++i;
        if(tokcode(i)!=SICON&&(parameter||(tokcode(i)!=SRCON&&tokcode(i)!=SDCON)))return 0;
        e=write_entry(k);
        if(e->flags&(PARAM|INIT|DIMS|FORMAL|RESULT))return 0;
        e->flags|=parameter?PARAM:INIT;e->negative=negative|((tokcode(i)-SICON)<<1);
        strcpy(e->value,tokstr(i++));
        if(!parameter&&tokcode(i++)!=SSLASH)return 0;
        if(parameter&&tokcode(i)==SRPAR)return tokcode(i+1)==SEOS;
        if(!parameter&&tokcode(i)==SEOS)return 1;
        if(tokcode(i++)!=SCOMMA)return 0;
    }
}
static int collect_exec(void)
{
    unsigned int i;
    int k,temp=-1;
    unsigned char t,widest=4;
    for(i=2;i<nt;i++){
        if(tokcode(i)==SDCON)widest=8;
        if(tokcode(i)==SRCON&&widest<5)widest=5;
        if(tokcode(i)!=SNAME)continue;
        if(i==2&&tokcode(1)==SCALL)continue;
        if(tokcode(i+1)==SLPAR&&(!strcmp(tokstr(i),"ABS")||!strcmp(tokstr(i),"MOD"))&&lookup(tokstr(i),0)<0)continue;
        if((k=lookup(tokstr(i),1))<0)return 0;
        if((entry(k)->flags&PARAM)&&i==2&&(tokcode(1)==SLET||tokcode(1)==SCALL))return 0;
        if(i==2&&tokcode(1)==SLET&&!strcmp(tokstr(i),"Z$A"))temp=k;
        t=entry(k)->type;
        if(!t)t=implicit[tokstr(i)[0]-'A'];
        if(t>widest)widest=t;
    }
    if(temp>=0&&entry(temp)->type<widest)write_entry(temp)->type=widest;
    return 1;
}
static int header(void)
{
    unsigned int c=tokcode(1),i=2;
    int k;
    unsigned char t=typecode(c);
    mainunit=c==SPROGRAM;
    if(t){
        if(tokcode(i)==SSTAR){if(t!=4||tokcode(i+1)!=SICON||strcmp(tokstr(i+1),"2"))return 0;t=2;i+=2;}
        if(tokcode(i++)!=SFUNCTION)return 0;
        if(tokcode(i)!=SNAME||(k=lookup(tokstr(i),1))<0)return 0;
        write_entry(k)->flags=RESULT;write_entry(k)->type=t;
    }else if(c!=SPROGRAM&&c!=SSUBROUTINE)return 0;
    if(tokcode(i++)!=SNAME)return 0;
    if(tokcode(i)==SLPAR){
        ++i;
        if(tokcode(i)!=SRPAR)for(;;){
            if(tokcode(i)!=SNAME||(k=lookup(tokstr(i++),1))<0)return 0;
            write_entry(k)->flags|=FORMAL;
            if(tokcode(i)!=SCOMMA)break;
            ++i;
        }
        if(tokcode(i++)!=SRPAR)return 0;
    }
    return tokcode(i)==SEOS;
}
static int emit_declarations(void)
{
    unsigned int i,j,n;
    unsigned char t;
    char digits[6],*p;
    Entry e;
    for(i=0;i<nn;i++){
        e=*entry(i);
        t=e.type?e.type:implicit[e.name[0]-'A'];
        if(e.flags&RESULT)continue;
        if(e.flags&PARAM){
            if(t!=2&&t!=4)return 0;
            continue;
        }
        if(!decl_start(t==5?SREAL:t==8?SDOUBLE:t==3?SLOGICAL:SINTEGER))return 0;
        if(t==2&&(!decl_emit(SSTAR,"")||!decl_emit(SICON,"2")))return 0;
        if(!decl_emit(SNAME,e.name))return 0;
        if(e.rank){
            if(!decl_emit(SLPAR,""))return 0;
            for(j=0;j<e.rank;j++){
                if(j&&!decl_emit(SCOMMA,""))return 0;
                n=e.dim[j];p=digits+5;*p=0;
                do{*--p='0'+n%10;n/=10;}while(n);
                if(!decl_emit(SICON,p))return 0;
            }
            if(!decl_emit(SRPAR,""))return 0;
        }
        if(!decl_end())return 0;
    }
    for(i=0;i<nn;i++){
        e=*entry(i);
        if(e.flags&INIT){
            if(!decl_start(SLET)||!decl_emit(SNAME,e.name)||!decl_emit(SEQUALS,"")||
               ((e.negative&1)&&!decl_emit(SMINUS,""))||!decl_emit(SICON+(e.negative>>1),e.value)||!decl_end())return 0;
        }
    }
    return 1;
}
static int copy_stmt(int substitute)
{
    unsigned int i;
    int k;
    Entry *e;
    for(i=0;i<nt;i++){
        if(substitute&&tokcode(i)==SNAME&&(k=lookup(tokstr(i),0))>=0){
            e=entry(k);
            if(e->flags&PARAM){
                if(i==2&&(tokcode(1)==SLET||tokcode(1)==SCALL||tokcode(1)==SDO))return 0;
                if(e->negative&&(!decl_emit(SLPAR,"")||!decl_emit(SMINUS,"")))return 0;
                if(!decl_emit(SICON,e->value))return 0;
                if(e->negative&&!decl_emit(SRPAR,""))return 0;
                continue;
            }
        }
        if(!original(i))return 0;
    }
    return 1;
}
static int normalize(void)
{
    unsigned int i,c;
    unsigned long begin,exec,finish;
    int started,explicit_header;
    for(i=0;i<4;i++)if(in_byte(&input)!="F7T1"[i])return 0;
    if(!out_bytes(&declout,"F7T1",4))return 0;
    for(;;){
        begin=decl_position();if(!read_stmt())return 0;
        if(!tokcode(0))return original(0)&&in_byte(&input)==-1;
        nn=0;for(i=0;i<32;i++)bucket[i]=65535u;
        for(i=0;i<26;i++)implicit[i]=(i>=8&&i<=13)?4:5;
        c=tokcode(1);
        explicit_header=c==SPROGRAM||c==SSUBROUTINE||c==SFUNCTION||
          (typecode(c)&&(tokcode(2)==SFUNCTION||(tokcode(2)==SSTAR&&tokcode(4)==SFUNCTION)));
        if(explicit_header){if(!header()||!copy_stmt(0))return 0;}
        else{
            mainunit=1;
            if(!decl_start(SPROGRAM)||!decl_emit(SNAME,"MAIN")||!decl_end())return 0;
            rewind_to(begin);
        }
        started=0;
        for(;;){
            begin=decl_position();if(!read_stmt()||!tokcode(0))return 0;
            c=tokcode(1);
            if(spec(c)){
                if(started||strcmp(tokstr(0),"00000"))return 0;
                if(c==SIMPLICIT){if(!implicit_stmt())return 0;}
                else if(c==SPARAM||c==SDATA){if(!constants(c==SPARAM))return 0;}
                else if(!declaration())return 0;
            }else{
                if(!started){exec=begin;started=1;}
                if(c==SEND)break;
                if(!collect_exec())return 0;
            }
        }
        finish=decl_position();
        if(!emit_declarations())return 0;
        rewind_to(exec);
        do{if(!read_stmt()||!copy_stmt(1))return 0;}while(decl_position()<finish);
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
    if(argc!=3)return pass_error("usage: f77decl tokens normalized");
    if(!in_open(&input,argv[1]))return pass_error("f77decl: input");
    if(!out_open(&declout,argv[2])){in_close(&input);return pass_error("f77decl: declout");}
#ifdef F77_X80
    fastinit();table_cache=fastalloc(512);
    if(table_cache&&!vol->find("/tmp/f7decl")){
        farinit(1);table_open(&names,"/tmp/f7decl",sizeof(Entry),namepages,sizeof(namepages));
        if(!setjmp(table_trap))ok=normalize();
        table_close(&names);
    }
#else
    ok=normalize();
#endif
    in_close(&input);
    if(!out_end(&declout,ok))return pass_error("f77decl: unsupported specification or invalid source");
    pass_ok("F77DECL OK");
#ifdef NATIVE_PIPE
    if(route){
        if(route=='=')return next_pass("/lib/f77parse",JOB "t /lib/f77.tbl " JOB "r =");
        return next_pass("/lib/f77skip","-math");
    }
#endif
    return 0;
}
