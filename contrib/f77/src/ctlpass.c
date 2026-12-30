/* Normalize executable control statements into the supported block IF,
 * direct GOTO and assignment subset. A listless assigned GOTO rescans
 * only its own unit for ASSIGN targets; ordinary sources are streamed.
 * Internal names containing '$' are impossible in source Fortran.
 * Expressions in arithmetic IF / computed GOTO are evaluated once.
 */
#include "passio.h"
#include "v7tokens.h"

#define MAXTOK 480
static PassInput ctl_in;
static PassOutput ctl_out;
static unsigned char raw[1800];
static unsigned int at[MAXTOK],nt,used;
static unsigned long unit_start;

static unsigned int tok(unsigned int i){return i<nt?raw[at[i]]:0;}
static char *val(unsigned int i){return (char*)raw+at[i]+2;}
static unsigned long tok_position(void){return ctl_in.offset-ctl_in.count+ctl_in.cursor;}
static void seek_to(unsigned long p){in_seek(&ctl_in,p);}
static int read_stmt(void)
{
    int c,n,j,b;
    nt=used=0;
    do{
        c=in_byte(&ctl_in);n=in_byte(&ctl_in);
        if(c<0||c>95||n<0||n>10||nt==MAXTOK||used+n+3>sizeof(raw))return 0;
        at[nt++]=used;raw[used++]=c;raw[used++]=n;
        for(j=0;j<n;j++){b=in_byte(&ctl_in);if(b<0)return 0;raw[used++]=b;}
        raw[used++]=0;
    }while(c&&c!=SEOS);
    return 1;
}
static int t(unsigned char c,const char *s)
{
    unsigned char n=strlen(s);
    return out_byte(&ctl_out,c)&&out_byte(&ctl_out,n)&&out_bytes(&ctl_out,s,n);
}
static int orig(unsigned int i)
{
    unsigned int p=at[i];
    return out_bytes(&ctl_out,(char*)raw+p,raw[p+1]+2);
}
static int range(unsigned int first,unsigned int last)
{
    while(first<last)if(!orig(first++))return 0;
    return 1;
}
static int begin(const char *label,unsigned char c)
{
    return t(SLABEL,label)&&t(c,"");
}
static int eos(void){return t(SEOS,"");}
static void decimal(char *s,unsigned long n)
{
    char rev[5];unsigned char i=0;
    do{rev[i++]='0'+n%10;n/=10;}while(n&&i<5);
    while(i)*s++=rev[--i];
    *s=0;
}
static unsigned long label_number(unsigned int i)
{
    unsigned long n=0;
    char *p;
    if(tok(i)!=SICON||strlen(val(i))>5)return 0;
    for(p=val(i);*p;p++){
        if(*p<'0'||*p>'9')return 0;
        n=n*10+*p-'0';
    }
    return n;
}
/* Returns index just after the balanced parenthesized expression. */
static unsigned int close_paren(unsigned int i)
{
    unsigned int depth=0;
    if(tok(i)!=SLPAR)return 0;
    for(;i<nt;i++){
        if(tok(i)==SLPAR)++depth;
        else if(tok(i)==SRPAR&&!--depth)return i+1;
    }
    return 0;
}
static int branch(const char *name,unsigned char rel,const char *value,const char *label)
{
    return begin("00000",SLOGIF)&&t(SLPAR,"")&&t(SNAME,name)&&t(rel,"")&&
        t(SICON,value)&&t(SRPAR,"")&&t(SGOTO,"")&&t(SICON,label)&&eos();
}
static int assign_expr(const char *label,const char *name,unsigned int first,unsigned int last)
{
    return begin(label,SLET)&&t(SNAME,name)&&t(SEQUALS,"")&&range(first,last)&&eos();
}
static int arithmetic(const char *lab,unsigned int i)
{
    unsigned int j=close_paren(i);
    if(!j||!label_number(j)||tok(j+1)!=SCOMMA||!label_number(j+2)||
       tok(j+3)!=SCOMMA||!label_number(j+4)||tok(j+5)!=SEOS)return 0;
    /* A scalar name is stable across these two comparisons: no
     * arithmetic conversion or temporary is needed. */
    {const char *name="Z$A";
    if(j==i+3&&tok(i+1)==SNAME){
        name=val(i+1);
        if(!begin(lab,SCONTINUE)||!eos())return 0;
    }else if(!assign_expr(lab,name,i+1,j-1))return 0;
    return branch(name,SLT,"0",val(j))&&branch(name,SEQ,"0",val(j+2))&&
        begin("00000",SGOTO)&&orig(j+4)&&eos();}
}
static int computed(const char *lab,unsigned int i)
{
    unsigned int j=close_paren(i),k,n=1;
    char index[6];
    if(!j)return 0;
    k=j;if(tok(k)==SCOMMA)++k;
    if(tok(k)==SEOS||!assign_expr(lab,"Z$I",k,nt-1))return 0;
    ++i;
    for(;;){
        if(!label_number(i))return 0;
        decimal(index,n++);
        if(!branch("Z$I",SEQ,index,val(i++)))return 0;
        if(tok(i)==SRPAR)return i+1==j;
        if(tok(i++)!=SCOMMA)return 0;
    }
}
static int assign_label(const char *lab,unsigned int i)
{
    if(!label_number(i)||tok(i+1)!=STO||tok(i+2)!=SNAME||tok(i+3)!=SEOS)return 0;
    return assign_expr(lab,val(i+2),i,i+1);
}
static int assigned_goto(const char *lab,unsigned int i)
{
    char num[6],name[7];
    unsigned int j;
    unsigned long resume,n;
    int found=0;
    if(tok(i)!=SNAME)return 0;
    strcpy(name,val(i++));
    /* Preserve any source label on the first emitted statement. */
    if(!begin(lab,SCONTINUE)||!eos())return 0;
    if(tok(i)==SCOMMA)++i;
    if(tok(i)==SEOS){
        resume=tok_position();seek_to(unit_start);
        for(;;){
            if(!read_stmt()||tok(0)!=SLABEL)return 0;
            for(j=1;j<nt;j++)if(tok(j)==SASSIGN){
                n=label_number(j+1);
                if(!n)return 0;
                decimal(num,n);
                if(!branch(name,SEQ,num,num))return 0;
                found=1;
            }
            if(tok(1)==SEND)break;
        }
        seek_to(resume);
        return found;
    }
    if(tok(i++)!=SLPAR)return 0;
    for(;;){
        if(!label_number(i)||!branch(name,SEQ,val(i),val(i)))return 0;
        ++i;
        if(tok(i)==SRPAR)return tok(i+1)==SEOS;
        if(tok(i++)!=SCOMMA)return 0;
    }
}
/* Rewrite logical IF followed by one supported executable statement into
 * a block. Direct GOTO and ordinary block IF are copied byte for byte. */
static int emit_stmt(const char *lab,unsigned int i)
{
    unsigned int j;
    switch(tok(i)){
    case SARITHIF:return arithmetic(lab,i+1);
    case SCOMPGOTO:return computed(lab,i+1);
    case SASSIGN:return assign_label(lab,i+1);
    case SASGOTO:return assigned_goto(lab,i+1);
    case SLOGIF:
        j=close_paren(i+1);
        if(!j)return 0;
        if(tok(j)==STHEN||tok(j)==SGOTO)break;
        switch(tok(j)){
        case SLET:case SCALL:case SPRINT:case SRETURN:case SSTOP:
        case SASSIGN:case SASGOTO:case SCOMPGOTO:case SCONTINUE:break;
        default:return 0;
        }
        if(!begin(lab,SLOGIF)||!range(i+1,j)||!t(STHEN,"")||!eos()||
           !emit_stmt("00000",j))return 0;
        return begin("00000",SENDIF)&&eos();
    default:break;
    }
    return t(SLABEL,lab)&&range(i,nt);
}
static int normalize(void)
{
    unsigned int i,c;
    for(i=0;i<4;i++)if(in_byte(&ctl_in)!="F7T1"[i])return 0;
    if(!out_bytes(&ctl_out,"F7T1",4))return 0;
    unit_start=tok_position();
    for(;;){
        if(!read_stmt())return 0;
        if(!tok(0))return orig(0)&&in_byte(&ctl_in)==-1;
        if(tok(0)!=SLABEL)return 0;
        c=tok(1);
        if(!emit_stmt(val(0),1))return 0;
        if(c==SEND)unit_start=tok_position();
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
    if(argc!=3)return pass_error("usage: f77ctl tokens normalized");
    if(!in_open(&ctl_in,argv[1]))return pass_error("f77ctl: input");
    if(!out_open(&ctl_out,argv[2])){in_close(&ctl_in);return pass_error("f77ctl: output");}
    ok=normalize();
    in_close(&ctl_in);
    if(!out_end(&ctl_out,ok))return pass_error("f77ctl: invalid or unsupported control statement");
    pass_ok("F77CTL OK");
#ifdef NATIVE_PIPE
    if(route){
        return next_pass("/lib/f77skip","-scan 7");
    }
#endif
    return 0;
}
