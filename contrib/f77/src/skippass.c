/* A cheap read-only token probe for optional normalization passes.
 * Only private compiler spool files may be aliased. The probe never
 * interprets expressions; uncertain cases use the original pass.
 * Host mode reports the decision for differential tests. */
#include "passio.h"
#include "v7tokens.h"

static PassInput input;
enum { IO, REL, CARGS, CHAR, INDEX, CPLX, CTL, SHARE, BOUND, MATH };
static const char *names[]={
    "/lib/f77io","/lib/f77rel","/lib/f77cargs","/lib/f77type","/lib/f77index","/lib/f77complex",
    "/lib/f77ctl","/lib/f77share","/lib/f77bound","/lib/f77math"
};
static int mathname(const char *s)
{
    return !strcmp(s,"SQRT")||!strcmp(s,"DSQRT")||!strcmp(s,"SIN")||
           !strcmp(s,"COS")||!strcmp(s,"EXP")||!strcmp(s,"ALOG");
}
static int type_decl(int k)
{
    return k==SINTEGER||k==SREAL||k==SDOUBLE||k==SLOGICAL;
}
/* Find the earliest required pass in [first,last]. Only decisions up
 * to that pass are valid: a rewrite may introduce new tokens. Lowering
 * best stops evaluating later predicates, even for long input files.
 * Malformed and oversized streams go to the original validator. */
static int first_needed(int first,int last)
{
    unsigned int pos=0,kind=0,statement=0;
    unsigned char at_end=1,callstate=0;
    int c,n,i,best=last+1;
    char value[11];
    for(i=0;i<4;i++)if(in_byte(&input)!="F7T1"[i])return first;
    for(;;){
        c=in_byte(&input);n=in_byte(&input);
        if(c<0||c>95||n<0||n>10)return first;
        for(i=0;i<n;i++){int b=in_byte(&input);if(b<0)return first;value[i]=b;}
        value[n]=0;
        if(!c)return !n&&!pos&&at_end&&in_byte(&input)==-1 ? best : first;
        if(!pos){if(c!=SLABEL||n!=5)return first;at_end=0;statement=0;kind=0;}
        if(pos==1){kind=c;callstate=0;}
        if(first<=IO && best>IO){
            if(c==SFORMAT||c==SREAD||c==SWRITE||c==SOPEN||c==SCLOSE||
               c==SREWIND||c==SBACKSPACE||c==SENDFILE)best=IO;
            if(kind==SPRINT&&pos>=2){
                if(pos==2&&c!=SSTAR)best=IO;
                if(pos==3&&c!=SCOMMA)best=IO;
                if(pos==4&&c!=SNAME&&c!=SICON&&c!=SRCON&&c!=SDCON)best=IO;
                if(pos==5&&c!=SEOS)best=IO;
                if(pos>5|| (c==SEOS&&pos!=5))best=IO;
            }
        }
        if(first<=REL && best>REL){
            if(c==SCHARACTER||c==SHOLLERITH)best=REL;
        }
        if(first<=CARGS && best>CARGS){
            if(c==SCHARACTER)best=CARGS;
        }
        if(first<=CHAR && best>CHAR){
            if(c==SCHARACTER||c==SHOLLERITH||c==SNAMEEQ||
               (c==SNAME&&!strcmp(value,"INDEX")))best=CHAR;
        }
        if(first<=INDEX && best>INDEX){
            if(c==SNAME&&!strcmp(value,"Z$IDX"))best=INDEX;
        }
        if(first<=CPLX && best>CPLX){
            if(c==SCOMPLEX||c==SHOLLERITH)best=CPLX;
            if((kind==SCALL||kind==SSUBROUTINE)&&pos>=3){
                if(pos==3){if(c!=SLPAR&&c!=SEOS)best=CPLX;callstate=1;}
                else if(callstate==1){if(c!=SNAME&&c!=SRPAR)best=CPLX;callstate=c==SNAME?2:3;}
                else if(callstate==2){if(c!=SCOMMA&&c!=SRPAR)best=CPLX;callstate=c==SCOMMA?1:3;}
                else if(c!=SEOS)best=CPLX;
            }
        }
        if(first<=CTL && best>CTL){
            if(c==SARITHIF||c==SCOMPGOTO||c==SASSIGN||c==SASGOTO||c==SLOGIF)best=CTL;
        }
        if(first<=SHARE && best>SHARE){
            if(c==SCOMMON||c==SSAVE||c==SEQUIV||c==SBLOCK||c==SDATA)best=SHARE;
        }
        if(first<=BOUND && best>BOUND){
            if(c==SDIMENSION||c==SCOLON||(type_decl(kind)&&c==SLPAR))best=BOUND;
        }
        if(first<=MATH && best>MATH){
            if(c==SNAME&&mathname(value))best=MATH;
        }
        if(best==first)return first;
        if(c==SEOS){
            if(pos<2||n)return first;
            at_end=kind==SEND;pos=0;
        }else{
            if(++pos>=416)return first; /* defer oversized statements */
            statement+=n+3;
            if(statement>1536)return first;
        }
    }
}

static int absent(int pass)
{
    return first_needed(pass,pass)>pass;
}
#ifdef F77_X80
/* After each rewrite, resume scanning at its successor on the new
 * immutable stream. No files or directory links are made for skips.
 * The final math check is on the canonical declarations. */
static int scan(int first)
{
    static const char *files[]={
        JOB "u", JOB "i", JOB "l", JOB "a", JOB "z", JOB "j",
        JOB "k", JOB "v", JOB "w", JOB "x"
    };
    const char *path;
    int pass;
    char *args=os->arguments;
    if(first==10){
        if(!in_open(&input,JOB "t"))return 2;
        pass=first_needed(MATH,MATH);
        in_close(&input);
        if(pass==MATH)
            return next_pass("/lib/f77math",JOB "t /lib/f77math.tbl " JOB "m +");
        return next_pass("/lib/f77parse",JOB "t /lib/f77.tbl " JOB "r +");
    }
    path=files[first];
    if(!in_open(&input,path))return 2;
    pass=first_needed(first,MATH);
    in_close(&input);
    strcpy(args,path);
    if(pass<MATH){
        strcat(args," ");strcat(args,files[pass+1]);strcat(args," +");
        os->command=(char*)names[pass];
    }else{
        /* Only the untouched, plain lexer stream can bypass storage
         * lowering. Other paths recheck math after declaration expansion. */
        strcat(args,first==0&&pass>MATH ? " " JOB "t =" : " " JOB "t +");
        os->command="/lib/f77decl";
    }
    os->monitor->m->refresh=7;
    return 0;
}
/* The caller's argument area survives an X80 overlay replacement. */
static int chain(int argc,char **argv,int pass)
{
    char args[128],*p=args;
    int i;
    for(i=2;i<argc;i++){
        if(strlen(argv[i])>=46||p-args+strlen(argv[i])+2>=sizeof(args))return 2;
        if(i>2)*p++=' ';
        strcpy(p,argv[i]);p+=strlen(p);
    }
    strcpy(os->arguments,args);
    /* The loader resolves the name before loading the next image. */
    os->command=(char*)names[pass];
    os->monitor->m->refresh=7;
    return 0;
}
int program(int argc,char **argv)
#else
int main(int argc,char **argv)
#endif
{
    int pass,skip;
#ifdef F77_X80
    if(argc==2&&!strcmp(argv[1],"-math"))return scan(10);
    if(argc==3&&!strcmp(argv[1],"-scan")&&argv[2][0]&&!argv[2][1]&&
       argv[2][0]>='0'&&argv[2][0]<='9')return scan(argv[2][0]-'0');
#else
    if(argc==5&&!strcmp(argv[1],"-range")){
        int first=argv[2][0]-'0',last=argv[3][0]-'0';
        if(first<0||last>MATH||last<first||!in_open(&input,argv[4]))return 2;
        printf("%d\n",first_needed(first,last));
        in_close(&input);
        return 0;
    }
#endif
    for(pass=0;pass<sizeof(names)/sizeof(names[0]);pass++)
        if(argc>1&&!strcmp(argv[1],names[pass]+5))break;
    if(pass==sizeof(names)/sizeof(names[0])||argc!=(pass==MATH?5:4))
        return pass_error("usage: f77skip pass input [table] output");
    if(!in_open(&input,argv[2]))return pass_error("f77skip: input");
    skip=absent(pass);in_close(&input);
#ifdef F77_X80
    /* Both paths must belong to this immutable private compilation spool. */
    if(skip&&!strncmp(argv[2],"/tmp/f77job/",12)&&
       !strncmp(argv[argc-1],"/tmp/f77job/",12)&&
       !vol->find(argv[argc-1])&&os->link(argv[2],argv[argc-1])){
        puts80("F77SKIP OK");return 0;
    }
    return chain(argc,argv,pass);
#else
    pass_ok(skip?"SKIP":"RUN");return 0;
#endif
}
