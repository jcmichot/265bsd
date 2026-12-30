/* UNIX V7 cat, contrib/v7/cat.c, LICENSE-Caldera.txt.
 * Transfert direct BRK sans tampon stdio et sans fstat sur descripteur. */
#include "io.h"
#define PROGRAM_NAME "cat"
#include "argv.h"
extern void closefd(void);
static int program(int argc,char **argv){
    int fflg=0;
    u8 fi,n,done;
    for(;argc>1 && !strcmp(argv[1],"-u");argc--,argv++){}
    if(argc<2){argc=2;fflg++;}
    while(--argc>0){
        if(fflg || !strcmp(*++argv,"-"))fi=0;
        else fi=openfile(*argv,0);
        while((n=readbuf(fi))!=0){
            do {
                FD=1;COUNT=n;done=putfd();
                if(!done||done>n)return 1;
                n-=done;
                if(n)memmove(BUF,BUF+done,n);
            }while(n);
        }
        if(fi){FD=fi;closefd();}
    }
    return 0;
}
