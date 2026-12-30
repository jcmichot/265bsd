/* Extended cc options. The ordinary K&R driver stays on its short path.
 * Each pass is an X80 tail call. Never keep pointers into the previous
 * pass, and bound every command before overwriting the caller's line. */
#include "lib.h"
#include <string.h>
#define EQ(a,b) (!strcmp(a,b))
#define MAXLINE 125
#define TAG 29       /* internal link plan, separated by ASCII GS */
#define TMP "/tmp/.pcc.o"

static char command[MAXLINE+1], plan[48], inputs[MAXLINE+1];
static char *objects[41], *overlays[41], *dest="a.out";
static u8 dialect,model,phase,nobj,npage;

static int error(const char *msg){
    outs("cc: ");puts80(msg);return 1;
}

static u8 word(char *buf,const char *s){
    if(strlen(buf)+strlen(s)+(*buf!=0)>MAXLINE)return 0;
    if(*buf)strcat(buf," ");
    strcat(buf,s);
    return 1;
}

static int chain(char *path){
    strcpy(os->arguments,command);
    os->command=path;
    os->monitor->m->refresh=7;
    return 0;
}

static u8 choose(u8 *field,u8 value){
    if(*field&&*field!=value)return 0;
    *field=value;
    return 1;
}

/* ld and ld32 own the temporary only for the exact -P form. */
static int linkplan(u8 clean){
    u8 i;
    if(4+clean+nobj+2*npage+(model=='X'||model=='B')>40)return 0;
    if(clean&&!word(command,"-P"))return 0;
    if(!word(command,"-o")||!word(command,dest)||
       !word(command,model=='X'?"/lib/crtx80.o":"/lib/crt0.o"))return 0;
    for(i=0;i<nobj;i++)if(!word(command,objects[i]))return 0;
    for(i=0;i<npage;i++)
        if(!word(command,"-V")||!word(command,overlays[i]))return 0;
    if(model=='X')return word(command,"/lib/libcx.a -X");
    return word(command,model=='B'?"-lc -K":"-lc");
}

/* The compiler already carries an output name through all passes.
 * For a single source, attach just the non-default link policy to
 * that name. This avoids a global state file and races between builds.
 * Long overlay lists can always be linked separately from .o files. */
static int pack(void){
    u8 i;
    if(strlen(dest)+2>=sizeof(plan))return 0;
    plan[0]=TAG;plan[1]=model;
    strcpy(plan+2,dest);
    for(i=0;i<npage;i++){
        unsigned len=strlen(plan);
        if(len+1+strlen(overlays[i])>=sizeof(plan))return 0;
        plan[len]=TAG;
        strcpy(plan+len+1,overlays[i]);
    }
    return 1;
}

static int finish(char *p){
    char *next;
    model=p[1];
    if(!strchr("XB3",model)||!p[2])return error("bad link plan");
    dest=p+2;p=dest;
    while((next=strchr(p,TAG))!=0){
        *next=0;p=next+1;
        if(!*p||npage==20)return error("bad overlay");
        overlays[npage++]=p;
    }
    objects[nobj++]=TMP;
    if(!linkplan(1))return error("link arguments");
    return chain(model=='3'?"/bin/ld32":npage?"/lib/ldwin":"/bin/ld");
}

int program(int argc,char **argv){
    u8 i;
    char *a,*dot,*src=0;
    u8 output=0;
    /* Private request from the cc and pcc entry points. */
    if(argc==2 && EQ(argv[1],":usage")){
        puts80("cc | pcc [options] file.c   or   cc [options] main.o [more.o lib.a ...]");
        puts80("  -help                 Show this summary. See man cc for examples.");
        puts80("  -kr    -std=kr        Select K&R C (default).");
        puts80("  -ansi                 C89 subset (aliases -std=c89 and -std=c90).");
        puts80("  -O                    Optimize K&R output with c2 and c2b (default).");
        puts80("  -O0                   Skip both K&R optimization passes.");
        puts80("  -Dname[=value]        Define a macro (default value 1).");
        puts80("  -E                    Preprocess only.");
        puts80("  -S                    Write 65C02 assembly.");
        puts80("  -c                    Produce an object without linking.");
        puts80("  -o path               Set output name (executable defaults to a.out).");
        puts80("  -mauto                Select BRK or promote to BRK32 for size.");
        puts80("  -mx80  -x80  -X       Foreground X80 with reduced libc.");
        puts80("  -mbrk  -brk           Force classic BRK.");
        puts80("  -mbrk32 -brk32 -32    Select the 32 KiB AUX arena.");
        puts80("  -V page.o             Add an overlay (repeatable, alias -overlay).");
        puts80("  -lc  -lcurses         Link libc or curses with object inputs.");
        return 0;
    }
    if(argc==3&&EQ(argv[1],"-P")&&*argv[2]==TAG)return finish(argv[2]);
    for(i=1;i<argc;i++){
        a=argv[i];
        if(strchr(a,TAG))return error("reserved byte");
        if(EQ(a,"-ansi")||EQ(a,"-std=c89")||EQ(a,"-std=c90")){
            if(!choose(&dialect,'a'))goto conflict;
        }else if(EQ(a,"-kr")||EQ(a,"-std=kr")){
            if(!choose(&dialect,'k'))goto conflict;
        }else if(EQ(a,"-mx80")||EQ(a,"-x80")||EQ(a,"-X")){
            if(!choose(&model,'X'))goto conflict;
        }else if(EQ(a,"-mbrk")||EQ(a,"-brk")){
            if(!choose(&model,'B'))goto conflict;
        }else if(EQ(a,"-mbrk32")||EQ(a,"-brk32")||EQ(a,"-32")){
            if(!choose(&model,'3'))goto conflict;
        }else if(EQ(a,"-mauto")){
            if(!choose(&model,'A'))goto conflict;
        }else if(EQ(a,"-V")||EQ(a,"-overlay")){
            if(++i==argc||npage==20||argv[i][0]=='-'||strchr(argv[i],TAG))
                return error("expected overlay.o");
            overlays[npage++]=argv[i];
        }else if(EQ(a,"-o")){
            if(output++||++i==argc||strlen(argv[i])>47||strchr(argv[i],TAG))
                return error("invalid output");
            dest=argv[i];
        }else if(EQ(a,"-c")||EQ(a,"-E")||EQ(a,"-S")){
            if(!choose(&phase,a[1]))goto conflict;
            if(!word(inputs,a))goto limit;
        }else if(EQ(a,"-lcurses")||EQ(a,"-lc")){
            objects[nobj++]=EQ(a,"-lcurses")?"/lib/libcurses.a":"/lib/libc.a";
        }else if(!strncmp(a,"-D",2)||EQ(a,"-O")||EQ(a,"-O0")){
            if(!word(inputs,a))goto limit;
        }else if(*a=='-')return error("unknown cc option");
        else{
            dot=strrchr(a,'.');
            if(dot&&(EQ(dot,".o")||EQ(dot,".a")))objects[nobj++]=a;
            else{
                if(src)return error("compile sources separately");
                src=a;
            }
        }
    }
    if(npage&&(!model||model=='A'))model='3';
    if(nobj){
        if(src||*inputs)return error("compile separately before linking");
        if(model=='X')for(i=0;i<nobj;i++)
            if(EQ(objects[i],"/lib/libcurses.a")||EQ(objects[i],"/lib/libc.a"))
                return error("use the X80 libc");
        if(!linkplan(0))goto limit;
        return chain(model=='3'?"/bin/ld32":npage?"/lib/ldwin":"/bin/ld");
    }
    if(!src)return error("missing input");
    if(phase&&npage)goto conflict;
    if(!phase&&vol->find(dest))return error("output exists");
    if(!phase&&(model=='B'||model=='X'||npage)){
        objects[nobj++]=TMP;
        if(!linkplan(1)||!pack())return error("link separately with -c");
        *command=0;output=1;dest=plan;
    }else if(!phase&&model=='3')word(command,"-32");
    if(*inputs&&!word(command,inputs))goto limit;
    if(output&&(!word(command,"-o")||!word(command,dest)))goto limit;
    if(!word(command,src))goto limit;
    return chain(dialect=='a'?"/lib/cca":"/bin/pcc");
conflict:
    return error("incompatible options");
limit:
    return error("arguments too long");
}
