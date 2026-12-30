/* A foreground f77 job exclusively owns the former make queue at AUX0
 * $1000. Save just one page pair across PCC, as and ld. The loader
 * resumes this image after each request with the child's exit status. */
#include "lib.h"
#include <string.h>

#define REQUEST ((char*)0x7100)
#define SPOOL "/tmp/f77job"
#define PREFIX SPOOL "/"
enum { COMPILE, LINK, FINISH };
static union {
    unsigned char page[512];
    struct { unsigned char stage,model; char dest[46]; } job;
} state;
#define jobstate state.job
static int path_ok(const char *s)
{
    unsigned char n=0,c;
    while((c=*s++)!=0){
        if(++n>45)return 0;
        if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||
             (c>='0'&&c<='9')||c=='/'||c=='.'||c=='_'||c=='-'))return 0;
    }
    return n!=0;
}
/* Read the directory once. Do not search V7 for every intermediate
 * that might have existed, and never unlink unfamiliar files. */
static int cleanup(void)
{
    static const char *names[]={"u","i","l","a","z","j","k","v","w","x","t","m","r","s","h.c","g.c","g.o"};
    char path[28],name[15];
    unsigned int pos,size,ino=vol->find(SPOOL);
    unsigned char i;
    if(!ino||vol->size(ino)>512)return 2;
    size=vol->size(ino);
    if(size<32||size%16||vol->read(ino,0,state.page,size)!=size)return 2;
    for(pos=32;pos<size;pos+=16){
        if(!state.page[pos]&&!state.page[pos+1])continue;
        memcpy(name,state.page+pos+2,14);name[14]=0;
        for(i=0;i<sizeof(names)/sizeof(names[0]);i++){
            if(!strcmp(name,names[i])){
                strcpy(path,PREFIX);strcat(path,name);
                if(!vol->unlink(path,0))return 2;
                break;
            }
        }
    }
    return 0;
}
static int dispatch(void)
{
    os->aux(2,0,16,state.page);
    os->monitor->m->refresh=6;
    return 0;
}
static int resume(void)
{
    static const char *links[]={
        "/bin/ld -X -o ","/bin/ld32 -o ","/lib/f77ovld -o "
    };
    if(*os->lastStatus)return 1;
    os->aux(1,0,16,state.page);
    if(jobstate.model>2||!path_ok(jobstate.dest))return 2;
    switch(jobstate.stage++){
    case COMPILE:
        strcpy(REQUEST,"/bin/cc -c -o " PREFIX "g.o " PREFIX "g.c");
        return dispatch();
    case LINK:
        strcpy(REQUEST,links[jobstate.model]);
        strcat(REQUEST,jobstate.dest);
        strcat(REQUEST," " PREFIX "g.o /lib/libF77.a /lib/libI77.a -lc");
        return dispatch();
    case FINISH:
        if(cleanup()||!vol->unlink(SPOOL,1)){
            puts80("f77: spool cleanup failed");return 2;
        }
        puts80("F77 DRIVER OK");return 0;
    }
    return 2;
}
int program(int argc,char **argv)
{
    if(os->monitor->m->refresh==2)return resume();
    if(argc==2&&!strcmp(argv[1],"-clean"))return cleanup();
    if(argc==4){
        if(!strcmp(argv[1],"-x80"))jobstate.model=0;
        else if(!strcmp(argv[1],"-brk32"))jobstate.model=1;
        else if(!strcmp(argv[1],"-overlay"))jobstate.model=2;
        else goto usage;
        ++argv;--argc;
    }
    if(argc!=3||!path_ok(argv[1])||!path_ok(argv[2])||argv[2][0]=='-'){
usage:
        puts80("usage: f77 [-x80|-brk32|-overlay] source.f output");
        return 2;
    }
    if(os->busy()){puts80("f77: job active");return 2;}
    if(vol->find(argv[2])||vol->find(SPOOL)){
        puts80("f77: output or spool exists");return 2;
    }
    if(!vol->create(SPOOL,1)){
        puts80("f77: cannot create spool");return 2;
    }
    jobstate.stage=COMPILE;
    strcpy(jobstate.dest,argv[2]);
    strcpy(REQUEST,"/lib/f77lex ");strcat(REQUEST,argv[1]);
    strcat(REQUEST," " PREFIX "u +");
    return dispatch();
}
