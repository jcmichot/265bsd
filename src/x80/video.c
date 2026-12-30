#include "lib.h"
#define VIDEO_QUERY
#include "video.h"
int program(int argc,char **argv){
    if(!VOWNER)puts80("video: free");
    else{outs("video owner ");os->decimal(VOWNER);outs(" page mask ");os->decimal(VPAGES);putchar(10);}
    puts80("text/lores $0400  HGR $2000  HGR2 $4000");
    return 0;
}
