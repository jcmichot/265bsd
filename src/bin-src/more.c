/* Pager BRK. Les données et le clavier de contrôle sont indépendants. */
#include "io.h"
#define PAGE (*(volatile u8*)0xe064-2)
#define PROGRAM_NAME "more"
#include "argv.h"
extern u8 query(void),closefd(void);
static u8 lines,column,terminal,buf[128];

static u8 page(void){
    u8 i,c;
    text("--More--");flush();
    do{FD=4;c=query();}while(c!=255&&c!=' '&&c!=13&&c!=10&&c!='q'&&c!='Q'&&c!=3&&c!=27);
    for(i=0;i<8;i++)emit(8);
    lines=(c==13||c==10)?1:PAGE;
    return c==' '||c==13||c==10;
}
static u8 show(u8 c){
    u8 n=1;
    if(!terminal){emit(c);return 1;}
    if(c==13)return 1;
    if(c==9){n=8-column%8;c=' ';}
    if(c<32&&c!=10)c='?';
    while(n--){
        if(!lines&&!page())return 0;
        emit(c);
        if(c==10||++column==*(volatile u8*)0xe063){column=0;lines--;}
    }
    return 1;
}
static int program(int argc,char **argv){
    u8 i,j,n,fd;
    FD=3;terminal=query();
    if(argc==1&&!BUF[0])error("usage: more file ...");
    lines=PAGE;
    for(i=1;i<argc||i==1;i++){
        fd=argc==1?0:openfile(argv[i],0);
        while((n=readbuf(fd))!=0){
            /* flush() réutilise la fenêtre BRK du processus. */
            memcpy(buf,BUF,n);
            for(j=0;j<n;j++)if(!show(buf[j]))goto done;
        }
        if(fd){FD=fd;closefd();}
    }
done:
    if(terminal&&column)emit(10);
    return 0;
}
