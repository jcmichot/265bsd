/* V7 fortune.c. Integer reservoir sampling replaces floating division. */
#include "game.h"
#include "lines.h"
static char candidate[500],chosen[500];
static void gameMain(int argc,char **argv){
    u16 count=0;
    openData(argc>1?argv[1]:"/usr/games/lib/fortunes");
    while(readLine(candidate,sizeof(candidate))){
        count++;
        if(rand()%count==0)strcpy(chosen,candidate);
    }
    puts80(chosen);
}
