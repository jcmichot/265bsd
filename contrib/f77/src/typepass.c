/* Lower scalar CHARACTER and COMPLEX to the existing numerical IR.
 * Each unit is scanned twice; variable metadata uses paged far storage.
 * Unsupported uses are rejected rather than compiled as numeric variables. */
#if defined(F77_REL)
#define RESUME_SCAN "-scan 2"
#elif defined(F77_ARGS)
#define RESUME_SCAN "-scan 3"
#elif defined(F77_COMPLEX)
#define RESUME_SCAN "-scan 6"
#else
#define RESUME_SCAN "-scan 4"
#endif
#include "passio.h"
#include "v7tokens.h"
#ifdef F77_X80
#include "fartable.h"
#endif
#ifdef F77_COMPLEX
#define MAXTOK 416
#define TOKEN_BYTES 1536
#elif defined(F77_ARGS)
#define MAXTOK 416
#define TOKEN_BYTES 1600
#else
#define MAXTOK 448
#define TOKEN_BYTES 1800
#endif
#define LIMIT 1024
static PassInput type_in;
static PassOutput type_out;
static unsigned char raw[TOKEN_BYTES];
static unsigned int at[MAXTOK],nt,used;
static unsigned int tok(unsigned int i){return i<nt?raw[at[i]]:0;}
static char *val(unsigned int i){return (char*)raw+at[i]+2;}
static unsigned long tok_position(void){return type_in.offset-type_in.count+type_in.cursor;}
static void seek_to(unsigned long p){in_seek(&type_in,p);}
static int read_stmt(void)
{
    int c,n,j,b;
    nt=used=0;
    do{
        c=in_byte(&type_in);n=in_byte(&type_in);
        if(c<0||c>95||n<0||n>10||nt==MAXTOK||used+n+3>sizeof(raw))return 0;
        at[nt++]=used;raw[used++]=c;raw[used++]=n;
        for(j=0;j<n;j++){b=in_byte(&type_in);if(b<0)return 0;raw[used++]=b;}
        raw[used++]=0;
    }while(c&&c!=SEOS);
    return 1;
}
static int t(unsigned char c,const char *s)
{
    unsigned char n=strlen(s);
    return out_byte(&type_out,c)&&out_byte(&type_out,n)&&out_bytes(&type_out,s,n);
}
static int orig(unsigned int i)
{
    unsigned int p=at[i];
    return out_bytes(&type_out,(char*)raw+p,raw[p+1]+2);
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
typedef struct {char name[7];unsigned char len,extent,flags;unsigned int base;} Type;
#ifdef F77_X80
static FarTable types;
static unsigned char typemap[32];
#define rec(i) ((Type*)table_at(&types,i))
#define wr(i) ((Type*)table_write(&types,i))
#else
static Type records[LIMIT];
#define rec(i) (&records[i])
#define wr(i) (&records[i])
#endif
static unsigned int count,nextbase;
static unsigned char printchar,tempcomplex;
#ifdef F77_COMPLEX
#define SPECIAL SCOMPLEX
#define PASSNAME "f77complex"
#define ARENA "/tmp/f7cplx"
#else
#define SPECIAL SCHARACTER
#ifdef F77_REL
#define PASSNAME "f77rel"
#define ARENA "/tmp/f7rel"
#elif defined(F77_ARGS)
#define PASSNAME "f77cargs"
#define ARENA "/tmp/f7cargs"
#else
#define PASSNAME "f77type"
#define ARENA "/tmp/f7types"
#endif
#endif
static int lookup(const char *name)
{
    unsigned int i;
    for(i=0;i<count;i++)if(!strcmp(name,rec(i)->name))return i;
    return -1;
}
static unsigned int decimal(const char *p)
{
    unsigned int n=0;
    while(*p){if(n>255)return 256;n=n*10+*p++-'0';}
    return n;
}
static int start(unsigned int kind){return t(SLABEL,"00000")&&t(kind,"");}
static int end(void){return t(SEOS,"");}
static int num(unsigned int i){return emit_number(i);}
static int declshort(const char *name,unsigned int n)
{
    return start(SINTEGER)&&t(SSTAR,"")&&num(2)&&t(SNAME,name)&&
           (!n||(t(SLPAR,"")&&num(n)&&t(SRPAR,"")))&&end();
}
/* Complex components have disjoint internal names, never user names. */
static void component(char *s,unsigned int id,unsigned char imag)
{
    s[0]='Z';s[1]='$';s[2]=imag?'M':'R';s[6]=0;
    s[5]='0'+id%10;id/=10;s[4]='0'+id%10;id/=10;s[3]='0'+id%10;
}
static int comp(unsigned int id,unsigned char imag)
{
    char s[7];component(s,id,imag);return t(SNAME,s);
}
static int declcomplex(unsigned int id)
{
    return start(SREAL)&&comp(id,0)&&t(SCOMMA,"")&&comp(id,1)&&end();
}
static int declaration(int output)
{
    unsigned int i=2,n=1,m,extent;
    int id;
    Type *p;
#ifndef F77_COMPLEX
    if(tok(i)==SSTAR){
        if(tok(i+1)!=SICON)return 0;
        n=decimal(val(i+1));i+=2;
    }
#endif
    if(!n||n>255)return 0;
    while(tok(i)==SNAME){
        id=lookup(val(i));m=n;
        if(!output){
            if(id>=0||count>=999)return 0;
            id=count++;p=wr(id);strcpy(p->name,val(i));
        }
        ++i;extent=0;
        if(tok(i)==SLPAR){
            if(tok(i+1)!=SICON||tok(i+2)!=SRPAR)return 0;
            extent=decimal(val(i+1));if(!extent||extent>255)return 0;
            i+=3;
        }
#ifndef F77_COMPLEX
        if(tok(i)==SSTAR){
            if(tok(i+1)!=SICON)return 0;
            m=decimal(val(i+1));i+=2;
        }
#endif
        if(!m||m>255)return 0;
        if(!output){
            p=wr(id);p->len=m;p->extent=extent;p->flags=0;p->base=0;
#ifdef F77_COMPLEX
            p->base=nextbase;
            nextbase+=extent?extent:1;if(nextbase>1000)return 0;
#endif
        }
#ifdef F77_COMPLEX
        else{
            unsigned int j,base=rec(id)->base;
            for(j=0;j<(extent?extent:1);j++)if(!declcomplex(base+j))return 0;
        }
#else
        else{
            if(extent&&m>1024/extent)return 0;
            if(!declshort(rec(id)->name,extent?m*extent:m))return 0;
        }
#endif
        if(tok(i)==SEOS)return 1;
        if(tok(i++)!=SCOMMA)return 0;
    }
    return 0;
}
static int element(const char *s,unsigned int i)
{
    return t(SNAME,s)&&t(SLPAR,"")&&num(i)&&t(SRPAR,"");
}
/* Preserve a statement's branch target when expanding to several statements. */
static int mark(void){return !strcmp(val(0),"00000")||(orig(0)&&t(SCONTINUE,"")&&end());}
static int emit_char(unsigned int i,int id,unsigned int index)
{
    if(!start(SLET)||!t(SNAME,"I$9999")||!t(SEQUALS,""))return 0;
    if(id<0){if(!num(i))return 0;}
    else if(!element(rec(id)->name,index))return 0;
    return end()&&start(SPRINT)&&t(SSTAR,"")&&t(SCOMMA,"")&&
           t(SNAME,"I$9999")&&end();
}
/* A fixed substring is represented by its first and last word in
 * the flattened character array. One-dimensional literal subscripts
 * are checked against the declared extent. Omitted substring bounds
 * default to the beginning/end of the element. */
static int char_ref(int id,unsigned int *i,unsigned int *lo,unsigned int *hi)
{
    unsigned int pos=*i,n=rec(id)->len,e=rec(id)->extent,base=0,l=1,h=n;
    if(e){
        if(tok(pos)!=SLPAR||tok(pos+1)!=SICON||tok(pos+2)!=SRPAR)return 0;
        base=decimal(val(pos+1));if(!base||base>e)return 0;
        base=(base-1)*n;pos+=3;
    }
    if(tok(pos)==SLPAR){
        ++pos;
        if(tok(pos)==SICON)l=decimal(val(pos++));
        if(tok(pos++)!=SCOLON)return 0;
        if(tok(pos)==SICON)h=decimal(val(pos++));
        if(tok(pos++)!=SRPAR||!l||l>h||h>n)return 0;
    }
    *lo=base+l;*hi=base+h;*i=pos;return 1;
}
/* Read RHS segments; assignment pads/truncates exactly the selected range.
 * Overlapping self assignment is rejected except an identical reference. */
static int character(int lhs,unsigned int i)
{
    unsigned int dst=1,j,last,value=0,limit=65535u,first;
    int id;
    char name[7];
    if(lhs>=0){
        strcpy(name,rec(lhs)->name);
        if(!char_ref(lhs,&i,&dst,&limit)||tok(i++)!=SEQUALS)return 0;
    }
    if(!mark())return 0;
    for(;;){
        if(tok(i)==SHOLLERITH&&tok(i+1)==SLPAR){
            i+=2;
            while(tok(i)==SICON){
                value=decimal(val(i++));
                if(dst<=limit){
                    if(lhs<0){if(!emit_char(value,-1,0))return 0;}
                    else if(!start(SLET)||!element(name,dst)||!t(SEQUALS,"")||!num(value)||!end())return 0;
                    ++dst;
                }
                if(tok(i)!=SCOMMA)break;
                ++i;
            }
            if(tok(i++)!=SRPAR)return 0;
        }else if(tok(i)==SNAME&&(id=lookup(val(i)))>=0){
            ++i;
            if(!char_ref(id,&i,&first,&last))return 0;
            if(id==lhs&&!(last<dst||first>limit)&&
               (first!=dst||tok(i)!=SEOS))return 0;
            for(j=first;j<=last&&dst<=limit;j++,dst++){
                if(lhs<0){if(!emit_char(0,id,j))return 0;}
                else if(!start(SLET)||!element(name,dst)||!t(SEQUALS,"")||
                        !element(rec(id)->name,j)||!end())return 0;
            }
        }else return 0;
        if(tok(i)==SEOS)break;
        if(tok(i++)!=SCONCAT)return 0;
    }
    if(lhs<0)return emit_char(10,-1,0);
    while(dst<=limit){
        if(!start(SLET)||!element(name,dst++)||!t(SEQUALS,"")||!num(32)||!end())return 0;
    }
    return 1;
}
#ifndef F77_COMPLEX
/* Pass fixed bounds alongside INDEX for the independent search pass.
 * The internal spelling cannot collide with a Fortran identifier. */
static int char_index(void)
{
    unsigned int i=6,lo,hi;
    int id;
    if(tok(i)!=SNAME||(id=lookup(val(i++)))<0||!char_ref(id,&i,&lo,&hi)||
       tok(i++)!=SCOMMA||tok(i)!=SHOLLERITH)return 0;
    return copy_range(0,4)&&t(SNAME,"Z$IDX")&&t(SLPAR,"")&&orig(6)&&
           t(SCOMMA,"")&&num(lo)&&t(SCOMMA,"")&&num(hi)&&t(SCOMMA,"")&&copy_range(i,nt);
}
#endif
/* A complex array is stored in two parallel REAL arrays. This
 * first array implementation validates literal one-dimensional indices. */
typedef struct {unsigned int id;} ZRef;
static int zref(unsigned int *p,ZRef *r)
{
    int id;
    unsigned int i=*p,extent;
    if(tok(i)!=SNAME||(id=lookup(val(i)))<0)return 0;
    extent=rec(id)->extent;r->id=rec(id)->base;++i;
    if(extent){
        if(tok(i)!=SLPAR||tok(i+1)!=SICON||tok(i+2)!=SRPAR)return 0;
        extent=rec(id)->extent;id=decimal(val(i+1));if(id<1||(unsigned int)id>extent)return 0;
        r->id+=id-1;i+=3;
    }
    *p=i;return 1;
}
static int zcomp(const ZRef *r,unsigned char imag)
{
    return comp(r->id,imag);
}
/* Rewrite REAL(Z) and AIMAG(Z) in ordinary scalar expressions. */
static int scalar(unsigned int a,unsigned int b)
{
    int id;
    unsigned int i,lo,hi;
    while(a<b){
#ifndef F77_COMPLEX
        if(tok(a)==SNAMEEQ){if(!t(SNAME,val(a++)))return 0;continue;}
        if(tok(a)==SNAME&&!strcmp(val(a),"LEN")&&tok(a+1)==SLPAR&&tok(a+2)==SNAME&&
           (id=lookup(val(a+2)))>=0){
            i=a+3;if(!char_ref(id,&i,&lo,&hi)||tok(i)!=SRPAR||!num(hi-lo+1))return 0;
            a=i+1;continue;
        }
#else
        if(tok(a)==SNAME&&tok(a+1)==SLPAR&&tok(a+2)==SNAME&&
           (!strcmp(val(a),"REAL")||!strcmp(val(a),"AIMAG"))&&lookup(val(a+2))>=0){
            ZRef r;
            i=a+2;if(!zref(&i,&r)||tok(i)!=SRPAR||!zcomp(&r,!strcmp(val(a),"AIMAG")))return 0;
            a=i+1;continue;
        }
#endif
        {
            if(tok(a)==SHOLLERITH||(tok(a)==SNAME&&lookup(val(a))>=0))return 0;
            if(!orig(a++))return 0;
        }
    }
    return 1;
}
static int zassign(const ZRef *r,unsigned char imag)
{
    return start(SLET)&&zcomp(r,imag)&&t(SEQUALS,"");
}
static int complex_assign(unsigned int lhs)
{
    unsigned int i=2,j,sep=0,depth=0,op,begin;
    ZRef dst,target,a,b;
    unsigned char k,conj=0;
    (void)lhs;
    if(!zref(&i,&target)||tok(i++)!=SEQUALS||!mark())return 0;
    begin=i;dst=target;
    if(tok(i)==SLPAR&&tok(nt-2)==SRPAR){
        for(j=i+1;j<nt-2;j++){
            if(tok(j)==SLPAR)++depth;
            else if(tok(j)==SRPAR)--depth;
            else if(tok(j)==SCOMMA&&!depth){if(sep)return 0;sep=j;}
            if(tok(j)==SNAME&&lookup(val(j))==(int)(lhs-1))dst.id=0;
        }
        if(!sep||!zassign(&dst,0)||!scalar(begin+1,sep)||!end()||
           !zassign(&dst,1)||!scalar(sep+1,nt-2)||!end())return 0;
    }else{
        if(tok(i)==SNAME&&!strcmp(val(i),"CONJG")&&tok(i+1)==SLPAR){conj=1;i+=2;}
        if(!zref(&i,&a))return 0;
        if(conj&&tok(i++)!=SRPAR)return 0;
        op=tok(i++);
        if(op==SEOS){
            for(k=0;k<2;k++)if(!zassign(&dst,k)||(conj&&k&&!t(SMINUS,""))||!zcomp(&a,k)||!end())return 0;
        }else{
            if(conj||(op!=SPLUS&&op!=SMINUS&&op!=SSTAR&&op!=SSLASH)||!zref(&i,&b)||tok(i)!=SEOS)return 0;
            if((op==SSTAR||op==SSLASH)&&(dst.id==a.id||dst.id==b.id))dst.id=0;
            if(op==SSLASH){
                if(!start(SLET)||!t(SNAME,"Z$D")||!t(SEQUALS,"")||
                   !zcomp(&b,0)||!t(SSTAR,"")||!zcomp(&b,0)||!t(SPLUS,"")||
                   !zcomp(&b,1)||!t(SSTAR,"")||!zcomp(&b,1)||!end())return 0;
            }
            for(k=0;k<2;k++){
                if(!zassign(&dst,k))return 0;
                if(op==SSTAR||op==SSLASH){
                    if(op==SSLASH&&!t(SLPAR,""))return 0;
                    if(!zcomp(&a,op==SSLASH?k:0)||!t(SSTAR,"")||!zcomp(&b,op==SSLASH?0:k)||
                       !t(op==SSLASH?(k?SMINUS:SPLUS):(k?SPLUS:SMINUS),"")||
                       !zcomp(&a,op==SSLASH?!k:1)||!t(SSTAR,"")||!zcomp(&b,op==SSLASH?1:!k))return 0;
                    if(op==SSLASH&&(!t(SRPAR,"")||!t(SSLASH,"")||!t(SNAME,"Z$D")))return 0;
                }else if(!zcomp(&a,k)||!t(op,"")||!zcomp(&b,k))return 0;
                if(!end())return 0;
            }
        }
    }
    if(!dst.id)for(j=0;j<2;j++)if(!zassign(&target,j)||!zcomp(&dst,j)||!end())return 0;
    return 1;
}
static int spec(void)
{
    unsigned int k=tok(1);
    return k==SPROGRAM||k==SSUBROUTINE||k==SFUNCTION||k==SBLOCK||
       k==SINTEGER||k==SLOGICAL||k==SREAL||k==SDOUBLE||k==SCHARACTER||
       k==SCOMPLEX||k==SPARAM||k==SDIMENSION||k==SIMPLICIT||k==SCOMMON||
       k==SDATA||k==SSAVE||k==SEQUIV;
}
#ifdef F77_COMPLEX
/* In the existing scalar ABI a complex actual/formal occupies two
 * REAL argument slots. The semantic pass checks the expanded signature. */
static int complex_args(void)
{
    unsigned int i=3;
    int id;
    ZRef r;
    if(tok(i)!=SLPAR)return scalar(0,nt);
    if(!copy_range(0,4))return 0;
    ++i;
    while(tok(i)==SNAME){
        id=lookup(val(i));
        if(id>=0){
            if(!zref(&i,&r)||!zcomp(&r,0)||!t(SCOMMA,"")||!zcomp(&r,1))return 0;
        }else if(!orig(i++))return 0;
        if(tok(i)!=SCOMMA)break;
        if(!orig(i++))return 0;
    }
    return tok(i)==SRPAR&&copy_range(i,nt);
}
#endif
#ifdef F77_REL
typedef struct {int id;unsigned int lo,hi,first,last;} CRef;
static int cref(unsigned int *p,CRef *r)
{
    unsigned int i=*p,n=0;
    r->id=-1;
    if(tok(i)==SNAME&&(r->id=lookup(val(i)))>=0){
        ++i;if(!char_ref(r->id,&i,&r->lo,&r->hi))return 0;
    }else if(tok(i)==SHOLLERITH&&tok(i+1)==SLPAR){
        i+=2;r->first=i;r->lo=1;
        while(tok(i)==SICON){++n;++i;if(tok(i)!=SCOMMA)break;++i;}
        if(tok(i++)!=SRPAR)return 0;
        r->hi=n;r->last=i-1;
    }else return 0;
    *p=i;return 1;
}
/* SNAMEEQ marks an already-lowered numeric character cell. The next
 * CHARACTER pass turns it back into SNAME, without reinterpreting it. */
static int cell(CRef *r,unsigned int j)
{
    unsigned int i=r->lo+j;
    if(i>r->hi)return num(32);
    if(r->id>=0)return t(SNAMEEQ,rec(r->id)->name)&&t(SLPAR,"")&&num(i)&&t(SRPAR,"");
    return orig(r->first+2*j);
}
static int compare_stmt(void)
{
    CRef a,b;
    unsigned int i=3,op,j,n,m,strict;
    if(!cref(&i,&a))return 0;
    op=tok(i++);if(op<SEQ||op>SNE||!cref(&i,&b)||tok(i++)!=SRPAR)return 0;
    n=a.hi-a.lo+1;m=b.hi-b.lo+1;if(m>n)n=m;
    if(!n||!orig(0)||!t(SLOGIF,"")||!t(SLPAR,""))return 0;
    if(op==SEQ||op==SNE){
        for(j=0;j<n;j++){
            if(j&&!t(op==SEQ?SAND:SOR,""))return 0;
            if(!cell(&a,j)||!t(op,"")||!cell(&b,j))return 0;
        }
    }else{
        /* Lexicographic order, padded with blanks. A bounded nested
         * expression preserves the original statement label and branch. */
        if(n>4)return 0;
        strict=(op==SLT||op==SLE)?SLT:SGT;
        for(j=0;j+1<n;j++){
            if(!t(SLPAR,"")||!cell(&a,j)||!t(strict,"")||!cell(&b,j)||
               !t(SOR,"")||!t(SLPAR,"")||!cell(&a,j)||!t(SEQ,"")||
               !cell(&b,j)||!t(SAND,""))return 0;
        }
        if(!cell(&a,j)||!t(op,"")||!cell(&b,j))return 0;
        while(j--)if(!t(SRPAR,"")||!t(SRPAR,""))return 0;
    }
    return t(SRPAR,"")&&copy_range(i,nt);
}
static int is_compare(void)
{
    return tok(1)==SLOGIF&&tok(2)==SLPAR&&
       ((tok(3)==SNAME&&lookup(val(3))>=0)||tok(3)==SHOLLERITH);
}
#endif
#ifdef F77_ARGS
/* Fixed-length CHARACTER arguments use one narrow scalar slot per
 * character in the existing copy-in/copy-out ABI (at most six slots).
 * Character arrays remain local to the routine. */
static void argname(char *s,unsigned int n)
{
    s[0]='Z';s[1]='$';s[2]='H';s[6]=0;
    s[5]='0'+n%10;n/=10;s[4]='0'+n%10;n/=10;s[3]='0'+n%10;
}
static int argmark(int id,unsigned char flag)
{
    Type *r=wr(id);
    if(r->extent||r->len>6)return 0;
    if(!r->base){
        r->base=nextbase;nextbase+=r->len;
        if(nextbase>1000)return 0;
    }
    r->flags|=flag;return 1;
}
static int argcell(const char *name,unsigned int i)
{
    return t(SNAMEEQ,name)&&t(SLPAR,"")&&num(i)&&t(SRPAR,"");
}
static int argcopy(int id,unsigned char intoarray)
{
    Type r;
    unsigned int j;
    char temp[7];
    r=*rec(id);
    for(j=0;j<r.len;j++){
        argname(temp,r.base+j);
        if(!start(SLET))return 0;
        if(intoarray){
            if(!argcell(r.name,j+1)||!t(SEQUALS,"")||!t(SNAME,temp))return 0;
        }else if(!t(SNAME,temp)||!t(SEQUALS,"")||!argcell(r.name,j+1))return 0;
        if(!end())return 0;
    }
    return 1;
}
static int argscan(void)
{
    unsigned int i;
    int id;
    if(tok(3)!=SLPAR)return 1;
    for(i=4;i<nt;i++)if(tok(i)==SNAME&&(id=lookup(val(i)))>=0&&!argmark(id,1))return 0;
    return 1;
}
static int argstmt(unsigned char formal)
{
    unsigned int i,j,n=0;
    int id;
    unsigned char special=0;
    Type r;
    char temp[7];
    if(tok(3)!=SLPAR)return copy_range(0,nt);
    for(i=4;i<nt;i++)if(tok(i)==SNAME&&(id=lookup(val(i)))>=0){
        special=1;if(formal&&!argmark(id,2))return 0;
    }
    if(!special)return copy_range(0,nt);
    if(formal){if(!copy_range(0,4))return 0;}
    else{
        if(!mark())return 0;
        for(i=4;i<nt;i++)if(tok(i)==SNAME&&(id=lookup(val(i)))>=0&&!argcopy(id,0))return 0;
        if(!start(SCALL)||!orig(2)||!t(SLPAR,""))return 0;
    }
    i=4;
    while(tok(i)==SNAME){
        id=lookup(val(i));
        if(id>=0){
            r=*rec(id);
            if(!r.base)return 0;
            for(j=0;j<r.len;j++){
                if(n++&&!t(SCOMMA,""))return 0;
                argname(temp,r.base+j);if(!t(SNAME,temp))return 0;
            }
        }else{
            if(n++&&!t(SCOMMA,""))return 0;
            if(!orig(i))return 0;
        }
        ++i;if(tok(i)!=SCOMMA)break;++i;
    }
    if(n>6||tok(i)!=SRPAR||!copy_range(i,nt))return 0;
    if(!formal)for(i=4;i<nt;i++)if(tok(i)==SNAME&&(id=lookup(val(i)))>=0&&!argcopy(id,1))return 0;
    return 1;
}
static int argentry(void)
{
    unsigned int i,j;
    char temp[7];
    Type r;
    for(i=0;i<count;i++){
        r=*rec(i);
        if(r.flags)for(j=0;j<r.len;j++){
            argname(temp,r.base+j);if(!declshort(temp,0))return 0;
        }
    }
    for(i=0;i<count;i++)if((rec(i)->flags&2)&&!argcopy(i,1))return 0;
    return 1;
}
static int argexit(void)
{
    unsigned int i;
    unsigned char any=0;
    for(i=0;i<count;i++)if(rec(i)->flags&2)any=1;
    if(!any)return copy_range(0,nt);
    if(!mark())return 0;
    for(i=0;i<count;i++)if((rec(i)->flags&2)&&!argcopy(i,0))return 0;
    return start(tok(1))&&end();
}
#endif
static int rewrite(void)
{
    int id;
    unsigned int k=tok(1);
#ifdef F77_REL
    if(is_compare())return compare_stmt();
    return copy_range(0,nt);
#elif defined(F77_ARGS)
    if(k==SSUBROUTINE||k==SCALL)return argstmt(k==SSUBROUTINE);
    if(k==SRETURN||k==SEND)return argexit();
    return copy_range(0,nt);
#else
    if(k==SPECIAL)return declaration(1);
#ifdef F77_COMPLEX
    if(k==SCALL||k==SSUBROUTINE)return complex_args();
#endif
    if(k==SLET&&tok(2)==SNAME&&(id=lookup(val(2)))>=0){
        #ifdef F77_COMPLEX
        return complex_assign(id+1);
#else
        return character(id,3);
#endif
    }
    #ifndef F77_COMPLEX
    if(k==SLET&&tok(2)==SNAME&&tok(3)==SEQUALS&&tok(4)==SNAME&&
       !strcmp(val(4),"INDEX")&&tok(5)==SLPAR)return char_index();
    if(k==SPRINT&&tok(2)==SSTAR&&tok(3)==SCOMMA){
        if(tok(4)==SHOLLERITH||(tok(4)==SNAME&&(id=lookup(val(4)))>=0))
            return character(-1,4);
    }
    #endif
    return scalar(0,nt);
#endif
}
static int normalize(void)
{
    unsigned int i,k;
    unsigned long first,last;
    unsigned char started;
    int id;
    for(i=0;i<4;i++)if(in_byte(&type_in)!="F7T1"[i])return 0;
    if(!out_bytes(&type_out,"F7T1",4))return 0;
    for(;;){
        first=tok_position();
        if(!read_stmt())return 0;
        if(!tok(0))return orig(0)&&in_byte(&type_in)==-1;
        count=0;nextbase=1;printchar=tempcomplex=0;
        do{
            k=tok(1);
            if(k==SPECIAL){if(!declaration(0))return 0;}
#ifdef F77_REL
            /* Comparison needs no temporary declaration. */
#elif defined(F77_ARGS)
            if(k==SCALL&&!argscan())return 0;
#elif !defined(F77_COMPLEX)
            if(k==SPRINT&&tok(2)==SSTAR&&tok(3)==SCOMMA){
                if(tok(4)==SHOLLERITH||(tok(4)==SNAME&&(id=lookup(val(4)))>=0))printchar=1;
            }
#else
            if(k==SLET&&tok(2)==SNAME&&(id=lookup(val(2)))>=0){
                unsigned int j=3;
                while(j<nt&&tok(j)!=SEQUALS)++j;
                for(++j;j<nt;j++){
                    if(tok(j)==SSLASH)tempcomplex|=2;
                    if(tok(j)==SNAME&&lookup(val(j))==id)tempcomplex|=1;
                }
            }
#endif
            if(k==SEND)break;
            if(!read_stmt()||!tok(0))return 0;
        }while(1);
        last=tok_position();seek_to(first);started=0;
        do{
            if(!read_stmt())return 0;
            if(!started&&!spec()){
                started=1;
#ifdef F77_REL
                /* No comparison temporary. */
#elif defined(F77_ARGS)
                if(!argentry())return 0;
#elif defined(F77_COMPLEX)
                if((tempcomplex&1)&&!declcomplex(0))return 0;
                if((tempcomplex&2)&&(!start(SREAL)||!t(SNAME,"Z$D")||!end()))return 0;
#else
                if(printchar&&!declshort("I$9999",0))return 0;
#endif
            }
            if(!rewrite())return 0;
        }while(tok_position()<last);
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
    if(argc!=3)return pass_error("usage: " PASSNAME " tokens normalized");
    if(!in_open(&type_in,argv[1]))return pass_error(PASSNAME ": input");
    if(!out_open(&type_out,argv[2])){in_close(&type_in);return pass_error(PASSNAME ": output");}
#ifdef F77_X80
    fastinit();table_cache=fastalloc(512);
    if(table_cache&&!vol->find(ARENA)){
        farinit(1);table_open(&types,ARENA,sizeof(Type),typemap,sizeof(typemap));
        if(!setjmp(table_trap))ok=normalize();
        table_close(&types);
    }
#else
    ok=normalize();
#endif
    in_close(&type_in);
    if(!out_end(&type_out,ok))return pass_error(PASSNAME ": unsupported type use");
    pass_ok(PASSNAME " OK");
#ifdef NATIVE_PIPE
    if(route){
        return next_pass("/lib/f77skip",RESUME_SCAN);
    }
#endif
    return 0;
}
