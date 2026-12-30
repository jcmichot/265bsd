/* Append just the intrinsic helper units needed by this source.
 * The helper stream is canonical F7T1 from runtime/math77.f. */
#include "passio.h"
#include "v7tokens.h"
#define MAXTOK 480
static PassInput type_in;
static PassOutput type_out;
static unsigned char raw[1800];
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
typedef struct {const char *name,*helper;unsigned char type;} Intrinsic;
static const Intrinsic funcs[]={
    {"SQRT","Z$SQ",SREAL},{"DSQRT","Z$DQ",SDOUBLE},
    {"SIN","Z$SI",SREAL},{"COS","Z$CO",SREAL},
    {"EXP","Z$EX",SREAL},{"ALOG","Z$LG",SREAL}
};
#define NF (sizeof(funcs)/sizeof(funcs[0]))
static unsigned char all,usedfunc,functions,hidden;
static int builtin(const char *name)
{
    unsigned char n;
    for(n=0;n<NF;n++)if(!strcmp(name,funcs[n].name))return n;
    return -1;
}
static int match(unsigned int i)
{
    int n;
    if(tok(i)!=SNAME||tok(i+1)!=SLPAR||tok(i+2)!=SNAME||tok(i+3)!=SRPAR)return -1;
    n=builtin(val(i));
    return n>=0&&!(hidden&(1<<n))?n:-1;
}
static int start(unsigned int kind){return t(SLABEL,"00000")&&t(kind,"");}
static int spec(unsigned int k)
{
    return k==SPROGRAM||k==SSUBROUTINE||k==SFUNCTION||k==SINTEGER||
           k==SREAL||k==SDOUBLE||k==SLOGICAL;
}
static int normalize(const char *table)
{
    unsigned int i,k;
    unsigned long first,last;
    unsigned char started;
    int id;
    for(i=0;i<4;i++)if(in_byte(&type_in)!="F7T1"[i])return 0;
    if(!out_bytes(&type_out,"F7T1",4))return 0;
    /* Explicitly defined functions override the intrinsic name. */
    first=tok_position();
    for(;;){
        if(!read_stmt())return 0;
        if(!tok(0))break;
        for(i=1;i<nt;i++)if(tok(i)==SFUNCTION&&tok(i+1)==SNAME){
            id=builtin(val(i+1));if(id>=0)functions|=1<<id;
        }
    }
    seek_to(first);
    for(;;){
        first=tok_position();usedfunc=started=0;hidden=functions;
        if(!read_stmt())return 0;
        if(!tok(0))break;
        for(;;){
            k=tok(1);
            /* Declared arrays are not intrinsic calls, even with one index. */
            if(spec(k)) {
                if(k==SREAL||k==SDOUBLE||k==SINTEGER||k==SLOGICAL)
                    for(i=2;i<nt;i++)if(tok(i)==SNAME&&tok(i+1)==SLPAR&&
                       tok(i+2)==SICON&&(id=builtin(val(i)))>=0)hidden|=1<<id;
            }else for(i=2;i<nt;i++)if((id=match(i))>=0)usedfunc|=1<<id;
            if(k==SEND)break;
            if(!read_stmt()||!tok(0))return 0;
        }
        all|=usedfunc;last=tok_position();seek_to(first);
        do{
            if(!read_stmt())return 0;
            k=tok(1);
            if(!started&&!spec(k)){
                started=1;
                for(i=0;i<NF;i++)if(usedfunc&(1<<i)){
                    if(!start(funcs[i].type)||!t(SNAME,funcs[i].helper)||!t(SEOS,""))return 0;
                }
            }
            for(i=0;i<nt;i++){
                id=spec(k)?-1:match(i);
                if(id>=0){if(!t(SNAME,funcs[id].helper))return 0;}
                else if(!orig(i))return 0;
            }
        }while(tok_position()<last);
    }
    if(!all)return orig(0)&&in_byte(&type_in)==-1;
    in_close(&type_in);
    if(!in_open(&type_in,table))return 0;
    for(i=0;i<4;i++)if(in_byte(&type_in)!="F7T1"[i])return 0;
    started=0;
    while(read_stmt()){
        if(!tok(0))return orig(0)&&in_byte(&type_in)==-1;
        if(tok(1)==SREAL||tok(1)==SDOUBLE){
            if(tok(2)==SFUNCTION){
                started=0;
                for(i=0;i<NF;i++)if(!strcmp(val(3),funcs[i].helper))started=(all&(1<<i))!=0;
            }
        }
        if(tok(1)==SSUBROUTINE){
            started=(!strcmp(val(2),"Z$RE")&&(all&12))||
                    (!strcmp(val(2),"Z$LR")&&(all&32));
        }
        if(started&&!copy_range(0,nt))return 0;
        if(tok(1)==SEND)started=0;
    }
    return 0;
}
#ifdef F77_X80
int program(int argc,char **argv)
#else
int main(int argc,char **argv)
#endif
{
    int ok;
#ifdef NATIVE_PIPE
    char route=0;
    if(argc==5 && (argv[argc-1][0]=='+'||argv[argc-1][0]=='=')&&!argv[argc-1][1])
        route=argv[--argc][0];
#endif
    if(argc!=4)return pass_error("usage: f77math tokens library normalized");
    if(!in_open(&type_in,argv[1]))return pass_error("f77math: input");
    if(!out_open(&type_out,argv[3])){in_close(&type_in);return pass_error("f77math: output");}
    ok=normalize(argv[2]);in_close(&type_in);
    if(!out_end(&type_out,ok))return pass_error("f77math: intrinsic lowering failed");
    pass_ok("F77MATH OK");
#ifdef NATIVE_PIPE
    if(route){
        return next_pass("/lib/f77parse",JOB "m /lib/f77.tbl " JOB "r +");
    }
#endif
    return 0;
}
