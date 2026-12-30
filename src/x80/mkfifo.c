#include "lib.h"
int program(int argc,char **argv){
    int i,rc=0;
    if(argc==1){puts80("usage: mkfifo path ...");return 2;}
    for(i=1;i<argc;i++)if(!vol->create(argv[i],2)){
        outs(argv[i]);puts80(": cannot create fifo");rc=1;
    }
    return rc;
}
