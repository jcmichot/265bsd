/* Lower internal Z$IDX records to ordered substring comparisons. */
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
static unsigned int decimal(const char *p)
{
    unsigned int n=0;
    while(*p){if(n>1024||*p<'0'||*p>'9')return 65535u;n=n*10+*p++-'0';}
    return n;
}
static int start(unsigned int kind){return t(SLABEL,"00000")&&t(kind,"");}
static int end(void){return t(SEOS,"");}
static int element(unsigned int i)
{
    return orig(6)&&t(SLPAR,"")&&emit_number(i)&&t(SRPAR,"");
}
static int index_stmt(void)
{
    unsigned int i=14,lo,hi,j,k,n=0;
    unsigned char pattern[16];
    if(tok(5)!=SLPAR||tok(6)!=SNAME||tok(7)!=SCOMMA||tok(8)!=SICON||
       tok(9)!=SCOMMA||tok(10)!=SICON||tok(11)!=SCOMMA||
       tok(12)!=SHOLLERITH||tok(13)!=SLPAR)return 0;
    lo=decimal(val(8));hi=decimal(val(10));
    if(!lo||lo>hi||hi>1024)return 0;
    while(tok(i)==SICON){
        if(n==16)return 0;
        pattern[n++]=(unsigned char)decimal(val(i++));
        if(tok(i)!=SCOMMA)break;
        ++i;
    }
    if(!n||tok(i++)!=SRPAR||tok(i++)!=SRPAR||tok(i)!=SEOS)return 0;
    if(strcmp(val(0),"00000")&&(!orig(0)||!t(SCONTINUE,"")||!end()))return 0;
    if(!start(SLET)||!orig(2)||!t(SEQUALS,"")||!emit_number(0)||!end())return 0;
    if(n>hi-lo+1)return 1;
    for(j=hi-n+1;j>=lo;j--){
        if(!start(SLOGIF)||!t(SLPAR,""))return 0;
        for(k=0;k<n;k++){
            if(k&&!t(SAND,""))return 0;
            if(!element(j+k)||!t(SEQ,"")||!emit_number(pattern[k]))return 0;
        }
        if(!t(SRPAR,"")||!t(STHEN,"")||!end()||
           !start(SLET)||!orig(2)||!t(SEQUALS,"")||!emit_number(j-lo+1)||!end()||
           !start(SENDIF)||!end())return 0;
        if(j==lo)break;
    }
    return 1;
}
static int normalize(void)
{
    unsigned int i;
    for(i=0;i<4;i++)if(in_byte(&type_in)!="F7T1"[i])return 0;
    if(!out_bytes(&type_out,"F7T1",4))return 0;
    while(read_stmt()){
        if(!tok(0))return orig(0)&&in_byte(&type_in)==-1;
        if(tok(1)==SLET&&tok(4)==SNAME&&!strcmp(val(4),"Z$IDX")){
            if(!index_stmt())return 0;
        }else if(!copy_range(0,nt))return 0;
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
    if(argc==4 && (argv[argc-1][0]=='+'||argv[argc-1][0]=='=')&&!argv[argc-1][1])
        route=argv[--argc][0];
#endif
    if(argc!=3)return pass_error("usage: f77index tokens normalized");
    if(!in_open(&type_in,argv[1]))return pass_error("f77index: input");
    if(!out_open(&type_out,argv[2])){in_close(&type_in);return pass_error("f77index: output");}
    ok=normalize();in_close(&type_in);
    if(!out_end(&type_out,ok))return pass_error("f77index: invalid INDEX");
    pass_ok("F77INDEX OK");
#ifdef NATIVE_PIPE
    if(route){
        return next_pass("/lib/f77skip","-scan 5");
    }
#endif
    return 0;
}
