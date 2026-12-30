/* Translate literal explicit array bounds to the existing one-based IR.
 * The size and every reference are adjusted, including nested array
 * references. No array storage is allocated in the compiler's MAIN bank.
 * Nonliteral explicit bounds are rejected, not silently approximated.
 */
#include "passio.h"
#include "v7tokens.h"
#ifdef F77_X80
#include "fartable.h"
#endif
#define MAXTOK 480
#define LIMIT 1024
typedef struct {char name[7];int lower[7];unsigned int next;unsigned char rank;} Bound;
#ifdef F77_X80
static FarTable bounds;
static unsigned char boundmap[64];
static Bound *bound_at(unsigned int i){return (Bound*)table_at(&bounds,i);}
static Bound *bound_write(unsigned int i){return (Bound*)table_write(&bounds,i);}
#else
static Bound bound_records[LIMIT];
#define bound_at(i) (&bound_records[i])
#define bound_write(i) (&bound_records[i])
#endif
static PassInput bound_in;
static PassOutput bound_out;
static unsigned char raw[1800];
static unsigned int at[MAXTOK],nt,used,nb,bucket[64];
static unsigned int tok(unsigned int i){return i<nt?raw[at[i]]:0;}
static char *val(unsigned int i){return (char*)raw+at[i]+2;}
static unsigned long tok_position(void){return bound_in.offset-bound_in.count+bound_in.cursor;}
static void seek_to(unsigned long p){in_seek(&bound_in,p);}
static int read_stmt(void)
{
    int c,n,j,b;
    nt=used=0;
    do{
        c=in_byte(&bound_in);n=in_byte(&bound_in);
        if(c<0||c>95||n<0||n>10||nt==MAXTOK||used+n+3>sizeof(raw))return 0;
        at[nt++]=used;raw[used++]=c;raw[used++]=n;
        for(j=0;j<n;j++){b=in_byte(&bound_in);if(b<0)return 0;raw[used++]=b;}
        raw[used++]=0;
    }while(c&&c!=SEOS);
    return 1;
}
static int t(unsigned char c,const char *s)
{
    unsigned char n=strlen(s);
    return out_byte(&bound_out,c)&&out_byte(&bound_out,n)&&out_bytes(&bound_out,s,n);
}
static int orig(unsigned int i)
{
    unsigned int p=at[i];
    return out_bytes(&bound_out,(char*)raw+p,raw[p+1]+2);
}
static int copy_range(unsigned int a,unsigned int b)
{
    while(a<b)if(!orig(a++))return 0;
    return 1;
}
static int emit_number(unsigned long n)
{
    char buf[6],*p=buf+5;*p=0;
    do{*--p='0'+n%10;n/=10;}while(n&&p>buf);
    return !n&&t(SICON,p);
}
static unsigned char hash(const char *s)
{
    unsigned char h=0;
    while(*s)h=(h<<3)^h^*s++;
    return h&63;
}
static int lookup(const char *s)
{
    unsigned int i=bucket[hash(s)];
    Bound *p;
    while(i!=65535u){
        p=bound_at(i);if(!strcmp(p->name,s))return i;i=p->next;
    }
    return -1;
}
static int insert(const char *s,const int *lower,unsigned char rank)
{
    unsigned char h=hash(s);
    Bound *p;
    if(nb==LIMIT||lookup(s)>=0)return 0;
    p=bound_write(nb);strcpy(p->name,s);
    memcpy(p->lower,lower,rank*sizeof(int));p->rank=rank;
    p->next=bucket[h];bucket[h]=nb++;
    return 1;
}
static int literal(unsigned int a,unsigned int b,long *v)
{
    unsigned char neg=0;
    char *p;
    unsigned long n=0;
    if(tok(a)==SMINUS||tok(a)==SPLUS){neg=tok(a)==SMINUS;++a;}
    if(a+1!=b||tok(a)!=SICON||strlen(val(a))>5)return 0;
    for(p=val(a);*p;p++){
        if(*p<'0'||*p>'9')return 0;
        n=n*10+*p-'0';
    }
    if(n>(neg?32768UL:32767UL))return 0;
    *v=neg?-(long)n:(long)n;return 1;
}
/* Find a comma or closing parenthesis at the current subscript level. */
static unsigned int delimiter(unsigned int i)
{
    unsigned int depth=0;
    for(;i<nt;i++){
        if(tok(i)==SLPAR)++depth;
        else if(tok(i)==SRPAR){if(!depth)return i;--depth;}
        else if(tok(i)==SCOMMA&&!depth)return i;
        else if(tok(i)==SEOS)return 0;
    }
    return 0;
}
static int declaration(void)
{
    unsigned int c=tok(1);
    if(c==SDIMENSION)return 1;
    if(c!=SINTEGER&&c!=SREAL&&c!=SDOUBLE&&c!=SLOGICAL)return 0;
    return tok(2)!=SFUNCTION&&!(tok(2)==SSTAR&&tok(4)==SFUNCTION);
}
/* Collect explicit lower bounds and emit the equivalent dimensions. */
static int shape(int output)
{
    unsigned int i=2,a,b,j,colon;
    unsigned char rank,explicit_bound;
    int lower[7];
    long lo,hi;
    char name[7];
    if(output&&!copy_range(0,2))return 0;
    if(tok(i)==SSTAR){
        if(output&&!copy_range(i,i+2))return 0;
        i+=2;
    }
    while(tok(i)==SNAME){
        strcpy(name,val(i));
        if(output&&!orig(i))return 0;
        ++i;
        if(tok(i)==SLPAR){
            if(output&&!orig(i))return 0;
            ++i;rank=explicit_bound=0;
            for(;;){
                a=i;b=delimiter(a);
                if(!b||a==b||rank==7)return 0;
                colon=0;
                for(j=a;j<b;j++)if(tok(j)==SCOLON){if(colon)return 0;colon=j;}
                lo=1;
                if(colon){
                    if(!literal(a,colon,&lo)||!literal(colon+1,b,&hi)||
                       hi<lo||hi-lo+1>1024)return 0;
                    explicit_bound=1;
                    if(output&&!emit_number((unsigned long)(hi-lo+1)))return 0;
                }else if(output&&!copy_range(a,b))return 0;
                lower[rank++]=(int)lo;
                if(output&&!orig(b))return 0;
                i=b+1;
                if(tok(b)==SRPAR)break;
            }
            if(!output&&explicit_bound&&!insert(name,lower,rank))return 0;
        }
        if(tok(i)==SEOS)return !output||orig(i);
        if(tok(i)!=SCOMMA)return 0;
        if(output&&!orig(i))return 0;
        ++i;
    }
    return 0;
}
static int rewrite_range(unsigned int first,unsigned int last,unsigned char depth)
{
    unsigned int i=first,j,k;
    int id;
    Bound shape;
    long shift;
    unsigned char rank;
    if(depth>10)return 0;
    while(i<last){
        if(tok(i)==SNAME&&tok(i+1)==SLPAR&&(id=lookup(val(i)))>=0){
            shape=*bound_at(id);
            if(!orig(i)||!orig(i+1))return 0;
            i+=2;rank=0;
            for(;;){
                j=delimiter(i);
                if(!j||j>=last||j==i||rank==shape.rank)return 0;
                shift=1L-(long)shape.lower[rank++];
                if(shift&&!t(SLPAR,""))return 0;
                if(!rewrite_range(i,j,depth+1))return 0;
                if(shift){
                    if(!t(shift<0?SMINUS:SPLUS,"")||
                       !emit_number(shift<0?(unsigned long)-shift:(unsigned long)shift)||
                       !t(SRPAR,""))return 0;
                }
                if(!orig(j))return 0;
                k=tok(j);i=j+1;
                if(k==SRPAR){if(rank!=shape.rank)return 0;break;}
            }
        }else if(!orig(i++))return 0;
    }
    return 1;
}
static int normalize(void)
{
    unsigned int i;
    unsigned long start,finish;
    for(i=0;i<4;i++)if(in_byte(&bound_in)!="F7T1"[i])return 0;
    if(!out_bytes(&bound_out,"F7T1",4))return 0;
    for(;;){
        start=tok_position();
        if(!read_stmt())return 0;
        if(!tok(0))return orig(0)&&in_byte(&bound_in)==-1;
        nb=0;for(i=0;i<64;i++)bucket[i]=65535u;
        for(;;){
            if(tok(0)!=SLABEL)return 0;
            if(declaration()&&!shape(0))return 0;
            if(tok(1)==SEND)break;
            if(!read_stmt())return 0;
        }
        finish=tok_position();seek_to(start);
        do{
            if(!read_stmt())return 0;
            if(declaration()){if(!shape(1))return 0;}
            else if(!rewrite_range(0,nt,0))return 0;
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
    if(argc!=3)return pass_error("usage: f77bound tokens normalized");
    if(!in_open(&bound_in,argv[1]))return pass_error("f77bound: input");
    if(!out_open(&bound_out,argv[2])){in_close(&bound_in);return pass_error("f77bound: output");}
#ifdef F77_X80
    fastinit();table_cache=fastalloc(512);
    if(table_cache&&!vol->find("/tmp/f7bounds")){
        farinit(1);table_open(&bounds,"/tmp/f7bounds",sizeof(Bound),boundmap,sizeof(boundmap));
        if(!setjmp(table_trap))ok=normalize();
        table_close(&bounds);
    }
#else
    ok=normalize();
#endif
    in_close(&bound_in);
    if(!out_end(&bound_out,ok))return pass_error("f77bound: invalid or unsupported array bounds");
    pass_ok("F77BOUND OK");
#ifdef NATIVE_PIPE
    if(route){
        return next_pass("/lib/f77skip","-scan 9");
    }
#endif
    return 0;
}
