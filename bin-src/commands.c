/* Programmes indépendants. Les macros CMD_* choisissent le point d'entrée
 * à la compilation. Aucun appel direct aux routines du noyau. */
#include "io.h"
static u8 failed;
#if defined(CMD_cmp)
static void command(char *arg) {
    char *other=split(arg),copy[128];
    u8 a=openfile(arg,0),b=openfile(other,0),n,i;
    u32 pos=0;
    do {
        n=readbuf(a);memcpy(copy,BUF,n);
        if(n!=readbuf(b))error("SIZE DIFFERS");
        for(i=0;i<n;i++)if(copy[i]!=BUF[i]){
            text("DIFFER BYTE ");number(pos+i+1);emit(10);failed=1;return;
        }
        pos+=n;
    }while(n);
}
#elif defined(CMD_touch)
static void command(char *arg) {
    char *p;
    if(!*arg)error("TOUCH FILE");
    while(*arg){
        p=split(arg);
        if(strlen(arg)>47)error("BAD NAME");
        strcpy(PATH,arg);
        if(touchfd())error("CREATE ERROR");
        arg=p;
    }
}
#elif defined(CMD_dirname)
static void command(char *arg) {
    char *q=split(arg),*p=arg+strlen(arg);
    while(p>arg+1&&p[-1]=='/')*--p=0;
    p=strrchr(arg,'/');
    if(!p)puts65(".");
    else if(p==arg)puts65("/");
    else {*p=0;puts65(arg);}
}
#elif defined(CMD_expr) || defined(CMD_printf)
static void integer(int x) {
    if(x<0)emit('-');
    number(x<0?0u-(u16)x:(u16)x);
}
static void expr(char *arg) {
    char *op=split(arg),*b=split(op);
    int x=atoi(arg),y=atoi(b),r;
    if(!*b||op[1]){error("EXPR SYNTAX");return;}
    switch(*op) {
    case '+':r=x+y;break;
    case '-':r=x-y;break;
    case '*':r=x*y;break;
    case '/':case '%':
        if(!y){error("DIVISION BY ZERO");return;}
        r=*op=='/'?x/y:x%y;break;
    case '=':r=!strcmp(arg,b);break;
    case '<':r=x<y;break;
    case '>':r=x>y;break;
    default:error("EXPR OP");return;
    }
    integer(r);emit(10);failed=!r;
}
/* Petits formats, sans dépendance au printf de la bibliothèque C. */
static void format(char *p) {
    char *v=split(p),*next;
    while(*p) {
        if(*p==92&&p[1]) {
            p++;emit(*p=='n'?10:*p=='t'?9:*p);
        } else if(*p=='%'&&p[1]) {
            if(*++p=='%')emit('%');
            else {
                next=split(v);
                if(*p=='s')text(v);
                else if(*p=='d')integer(atoi(v));
                else if(*p=='c'&&*v)emit(*v);
                else {error("FORMAT");return;}
                v=next;
            }
        } else emit(*p==31?32:*p);
        p++;
    }
}
#ifdef CMD_expr
#define command expr
#else
#define command format
#endif
#elif defined(CMD_tee)
static void command(char *arg) {
    u8 fd=openfile(arg,1),n;
    while((n=readbuf(0))!=0){
        FD=fd;COUNT=n;if(putfd()!=n)error("WRITE ERROR");
        FD=1;COUNT=n;if(putfd()!=n)error("SHORT WRITE");
    }
}
#else
/* Réserver une marge pour le code, la pile et le tableau de lignes. */
static char data[4096];
#if !defined(CMD_sed) && !defined(CMD_tr)
static char *rows[256];
#endif
static u16 input(char *file) {
    u8 fd=openfile(file,0),n;
    u16 total=0;
    while((n=readbuf(fd))!=0) {
        if(total+n>4095)error("FILTER LIMIT");
        memcpy(data+total,BUF,n);total+=n;
    }
    data[total]=0;
    return total;
}
#ifdef CMD_sed
static void command(char *arg) {
    char *file=split(arg),*from=arg+2,*to,*flags,*p;
    u8 global,done=0,n;
    if(*arg!='s'||!arg[1]||!(to=strchr(from,arg[1]))||to==from||
       !(flags=strchr(to+1,arg[1]))){error("SED SYNTAX");return;}
    *to++=0;*flags++=0;
    global=!strcmp(flags,"g");
    if(*flags&&!global){error("SED FLAG");return;}
    n=strlen(from);
    input(file);
    if(failed)return;
    for(p=data;*p;) {
        if(!done&&*p==*from&&!strncmp(p,from,n)){
            text(to);p+=n;done=!global;
        } else {
            if(*p==10)done=0;
            emit(*p++);
        }
    }
}
#else
static void command(char *arg) {
    char *p,*q,*a=arg,*b=arg,*file=arg,*end;
    u16 i,j,n,count=0;
    u8 reverse=0,unique=0,field=1,delim=9,c;
#ifdef CMD_tr
    {
        b=split(a);file=split(b);
        if(!*a||!*b){error("TR SETS");return;}
    }
#elif defined(CMD_cut)
    {
        while(*file=='-') {
            p=file;file=split(p);
            if(p[1]=='d'&&p[2])delim=p[2];
            else if(p[1]=='f'&&atoi(p+2)>0)field=atoi(p+2);
            else {error("CUT -dX -fN");return;}
        }
    }
#elif defined(CMD_sort)
    {
        if(!strncmp(file,"-r ",3)||!strcmp(file,"-r"))reverse=1;
        if(!strncmp(file,"-u ",3)||!strcmp(file,"-u"))unique=1;
        if(reverse||unique)file=split(file);
    }
#elif defined(CMD_uniq)
    unique=1;
#endif
    n=input(file);
    if(failed)return;
#ifdef CMD_tr
    {
        for(i=0;i<n;i++) {
            c=data[i];p=strchr(a,c);
            if(a[1]=='-'&&a[2]&&!a[3]&&b[1]=='-'&&b[2]&&!b[3]) {
                if(c>=a[0]&&c<=a[2])c+=b[0]-a[0];
            } else if(p)c=b[p-a<strlen(b)?p-a:strlen(b)-1];
            emit(c);
        }
        return;
    }
#else
    end=data+n;
    for(p=data;p<end;p=q) {
        if(count==256){error("LINE LIMIT");return;}
        q=strchr(p,10);
        if(q)*q++=0;else q=end;
        j=count++;
#ifdef CMD_sort
        while(j) {
            int diff=strcmp(rows[j-1],p);
            if(reverse?diff>=0:diff<=0)break;
            rows[j]=rows[j-1];j--;
        }
#endif
        rows[j]=p;
    }
    for(i=0;i<count;i++) {
#ifdef CMD_tac
        p=rows[count-1-i];
#else
        p=rows[i];
#endif
        if(unique&&i&&!strcmp(p,rows[i-1]))continue;
#ifdef CMD_nl
        number(i+1);emit(9);
#elif defined(CMD_rev)
        {
            q=p+strlen(p);while(q>p)emit(*--q);
            emit(10);continue;
        }
#elif defined(CMD_cut)
        if(strchr(p,delim)) {
            for(j=1;j<field;j++){
                p=strchr(p,delim);
                if(!p)break;
                p++;
            }
            if(!p)p="";
            q=strchr(p,delim);if(q)*q=0;
        }
#endif
        puts65(p);
    }
#endif
}
#endif
#endif
int entry(void) {
    command(args);flush();return failed;
}
