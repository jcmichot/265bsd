/* Export every target word. The harness compares the file byte for
 * byte against the table image generated from GNU y.tab.c. */
#include "unistd.h"
#include "mp.h"
#include <fcntl.h>
extern int __fastcall__ mp_word(unsigned);
extern unsigned mp_current, parser_words;
static int block[64];

#pragma code-name ("MP0")
static int dump(void){
    unsigned i=0, used;
    int fd=open("/words",O_WRONLY|O_CREAT|O_TRUNC,0666);
    if(fd<0)return 1;
    while(i<parser_words){
        used=0;
        while(used<64 && i<parser_words)block[used++]=mp_word(i++);
        if(write(fd,block,used*2)!=used*2)return 2;
    }
    return close(fd);
}
#pragma code-name ("CODE")
int entry(void){
    if(mpmap(0))return 3;
    mp_current=0;
    if(dump())return 4;
    write(1,"Pager OK\n",9);
    return 0;
}
