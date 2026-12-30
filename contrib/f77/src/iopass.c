/* Lower sequential formatted I/O into ordinary typed expressions.
 * Reserved static markers are translated into runtime calls by f77static.
 * FORMAT descriptors are collected before the executable pass. */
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
#define FORMATS 24
#define FIELDS 24
typedef struct {unsigned long label;unsigned char n,field[FIELDS];} Format;
static Format formats[FORMATS];
static unsigned char nf;
static int start(unsigned int kind){return t(SLABEL,"00000")&&t(kind,"");}
static int end(void){return t(SEOS,"");}
static unsigned int decimal(const char *p)
{
    unsigned int n=0;
    while(*p){if(*p<'0'||*p>'9'||n>1000)return 65535u;n=n*10+*p++-'0';}
    return n;
}
static unsigned long labnum(const char *p)
{
    unsigned long n=0;
    while(*p)n=n*10+*p++-'0';
    return n;
}
static int marker(const char *name,unsigned int value)
{
    return start(SLET)&&t(SNAME,name)&&t(SEQUALS,"")&&emit_number(value)&&end()&&
           start(SPRINT)&&t(SSTAR,"")&&t(SCOMMA,"")&&t(SNAME,name)&&end();
}
static int cmd(unsigned int v){return marker("I$9998",v);}
static int decl(const char *name){return start(SINTEGER)&&t(SSTAR,"")&&t(SICON,"2")&&t(SNAME,name)&&end();}
static int mark(void){return !strcmp(val(0),"00000")||(orig(0)&&t(SCONTINUE,"")&&end());}
static int fmt_collect(void)
{
    Format *f;
    unsigned int i=3,n=1,w,j;
    char *p;
    if(nf==FORMATS||!strcmp(val(0),"00000")||tok(2)!=SLPAR)return 0;
    f=&formats[nf++];f->label=labnum(val(0));f->n=0;
    for(j=0;j+1<nf;j++)if(formats[j].label==f->label)return 0;
    for(;;){
        if(tok(i)==SICON){n=decimal(val(i++));if(!n||n>FIELDS)return 0;}
        else n=1;
        if(tok(i)==SSLASH){w=255;++i;}
        else if(tok(i)==SHOLLERITH&&tok(i+1)==SLPAR){
            if(n!=1)return 0;
            i+=2;
            while(tok(i)==SICON){
                w=decimal(val(i++));if(w>125||f->n==FIELDS)return 0;
                f->field[f->n++]=(unsigned char)(128+w);
                if(tok(i)!=SCOMMA)break;
                ++i;
            }
            if(tok(i++)!=SRPAR)return 0;
            if(tok(i)==SRPAR)return tok(i+1)==SEOS;
            if(tok(i++)!=SCOMMA)return 0;
            continue;
        }
        else {
            if(tok(i)!=SNAME)return 0;
            p=val(i++);
            if(*p=='X'&&!p[1]){w=254;}
            else if(*p=='I'||*p=='F'||*p=='A'){
                char kind=*p++;
                w=*p?decimal(p):0;
                if(w>99||(!w&&kind!='A'))return 0;
                if(kind=='F'){
                    if(tok(i)!=SRCON||strcmp(val(i),".3"))return 0;
                    ++i;
                }
            }else return 0;
        }
        if(n>(unsigned int)(FIELDS-f->n))return 0;
        while(n--)f->field[f->n++]=(unsigned char)w;
        if(tok(i)==SRPAR)return tok(i+1)==SEOS;
        if(tok(i++)!=SCOMMA)return 0;
    }
}
static Format *fmt_find(unsigned long label)
{
    unsigned char i;
    for(i=0;i<nf;i++)if(formats[i].label==label)return &formats[i];
    return 0;
}
static unsigned int item_end(unsigned int i)
{
    unsigned int depth=0;
    for(;i<nt;i++){
        if(tok(i)==SLPAR)++depth;
        else if(tok(i)==SRPAR){if(!depth)return 0;--depth;}
        else if(!depth&&(tok(i)==SCOMMA||tok(i)==SEOS))return i;
    }
    return 0;
}
static int unit_number(unsigned int *p,unsigned int fallback)
{
    unsigned int i=*p,n;
    if(tok(i)==SNAME&&!strcmp(val(i),"UNIT")&&tok(i+1)==SEQUALS)i+=2;
    if(tok(i)==SSTAR)n=fallback;
    else if(tok(i)==SICON)n=decimal(val(i));
    else return -1;
    if(n>15||n==0)return -1;
    *p=i+1;return n;
}
static int control(unsigned int k)
{
    unsigned int i=2,n=0;
    int u;
    unsigned char par=tok(i)==SLPAR;
    if(par)++i;
    u=unit_number(&i,0);
    if(u<0||!mark())return 0;
    if(k==SOPEN){
        if(!par||tok(i++)!=SCOMMA||tok(i)!=SNAME||strcmp(val(i++),"FILE")||
           tok(i++)!=SEQUALS||tok(i++)!=SHOLLERITH||tok(i++)!=SLPAR||!cmd(10))return 0;
        while(tok(i)==SICON){
            if(++n>47||!marker("I$9997",decimal(val(i++))))return 0;
            if(tok(i)!=SCOMMA)break;
            ++i;
        }
        if(!n||tok(i++)!=SRPAR||tok(i++)!=SRPAR||tok(i)!=SEOS)return 0;
        return cmd(200+u);
    }
    if(par&&tok(i++)!=SRPAR)return 0;
    if(tok(i)!=SEOS)return 0;
    return cmd((k==SCLOSE?300:k==SREWIND?400:k==SENDFILE?500:600)+u);
}
/* List-directed READ and WRITE; PRINT with a format or several items
 * uses the same record machine. Old one-item PRINT stays unchanged. */
static int transfer(unsigned int k)
{
    unsigned int i=2,f=0,j,field=0,w;
    int u=k==SREAD?5:6;
    unsigned char input=k==SREAD,par=tok(i)==SLPAR;
    Format *fmt=0;
    if(par){
        ++i;u=unit_number(&i,u);
        if(u<0||tok(i++)!=SCOMMA)return 0;
        if(tok(i)==SNAME&&!strcmp(val(i),"FMT")&&tok(i+1)==SEQUALS)i+=2;
    }else if(k==SWRITE)return 0;
    if(tok(i)==SICON){fmt=fmt_find(labnum(val(i)));if(!fmt)return 0;}
    else if(tok(i)!=SSTAR)return 0;
    ++i;
    if(par){if(tok(i++)!=SRPAR)return 0;}
    else if(tok(i)==SCOMMA)++i;
    else return 0;
    if(k==SPRINT&&!fmt&&(j=item_end(i))&&tok(j)==SEOS)return copy_range(0,nt);
    if(!mark()||!cmd((input?700:100)+u))return 0;
    while(tok(i)!=SEOS){
        j=item_end(i);if(!j||j==i)return 0;
        if(fmt){
            for(;;){
                if(field==fmt->n){if(!cmd(4))return 0;field=0;}
                w=fmt->field[field++];
                if(w<128)break;
                if(input||!cmd(w==254?2:w==255?4:1000+w-128))return 0;
                if(++f>FIELDS*2)return 0;
            }
            if(!marker("I$9995",w))return 0;
        }else if(i>2&&field++&&!input&&!cmd(2))return 0;
        if(input){
            if(!start(SLET)||!copy_range(i,j)||!t(SEQUALS,"")||!t(SNAME,"I$9996")||!end())return 0;
        }else if(!start(SPRINT)||!t(SSTAR,"")||!t(SCOMMA,"")||!copy_range(i,j)||!end())return 0;
        i=j;
        if(tok(i)==SCOMMA)++i;
        else if(tok(i)!=SEOS)return 0;
    }
    if(fmt&&!input)while(field<fmt->n){
        w=fmt->field[field++];if(w<128)break;
        if(!cmd(w==254?2:w==255?4:1000+w-128))return 0;
    }
    return cmd(input?5:3);
}
static int spec(unsigned int k)
{
    return k==SPROGRAM||k==SSUBROUTINE||k==SFUNCTION||k==SBLOCK||
       k==SINTEGER||k==SREAL||k==SDOUBLE||k==SLOGICAL||k==SCHARACTER||
       k==SCOMPLEX||k==SPARAM||k==SDIMENSION||k==SIMPLICIT||k==SCOMMON||
       k==SDATA||k==SSAVE||k==SEQUIV||k==SFORMAT;
}
static int managed(unsigned int k)
{
    return k==SPRINT||k==SREAD||k==SWRITE||k==SOPEN||k==SCLOSE||
           k==SREWIND||k==SBACKSPACE||k==SENDFILE;
}
static int normalize(void)
{
    unsigned int i,k,j;
    unsigned long first,last;
    unsigned char needed,started;
    for(i=0;i<4;i++)if(in_byte(&type_in)!="F7T1"[i])return 0;
    if(!out_bytes(&type_out,"F7T1",4))return 0;
    for(;;){
        first=tok_position();nf=needed=started=0;
        if(!read_stmt())return 0;
        if(!tok(0))return orig(0)&&in_byte(&type_in)==-1;
        for(;;){
            k=tok(1);
            if(k==SFORMAT){if(!fmt_collect())return 0;}
            else if(managed(k)){
                if(k!=SPRINT||tok(2)!=SSTAR||!(j=item_end(4))||tok(j)!=SEOS)needed=1;
            }
            if(k==SEND)break;
            if(!read_stmt()||!tok(0))return 0;
        }
        last=tok_position();seek_to(first);
        do{
            if(!read_stmt())return 0;
            k=tok(1);
            if(!started&&!spec(k)){
                started=1;
                if(needed&&(!decl("I$9998")||!decl("I$9997")||!decl("I$9996")||!decl("I$9995")))return 0;
            }
            if(k==SFORMAT)continue;
            if(k==SPRINT||k==SREAD||k==SWRITE){if(!transfer(k))return 0;}
            else if(managed(k)){if(!control(k))return 0;}
            else if(!copy_range(0,nt))return 0;
        }while(tok_position()<last);
    }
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
    if(argc!=3)return pass_error("usage: f77io tokens normalized");
    if(!in_open(&type_in,argv[1]))return pass_error("f77io: input");
    if(!out_open(&type_out,argv[2])){in_close(&type_in);return pass_error("f77io: output");}
    ok=normalize();in_close(&type_in);
    if(!out_end(&type_out,ok))return pass_error("f77io: invalid or unsupported I/O");
    pass_ok("F77IO OK");
#ifdef NATIVE_PIPE
    if(route){
        return next_pass("/lib/f77skip","-scan 1");
    }
#endif
    return 0;
}
