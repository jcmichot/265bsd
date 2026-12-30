/* Exercise long returns, pointer arguments and a cross-bank call
 * inside strtol. Inputs are mutable to prevent constant folding. */
#include <stdlib.h>
#include <string.h>
#include "mp.h"
extern unsigned mp_current;
extern unsigned char putfd(void);
static char sample[]="-12345678end";
#pragma code-name ("MP0")
static int convert(void){
    char *end;
    long n=strtol(sample,&end,10);
    if(n!=-12345678L||*end!='e')return 1;
    sample[0]='+';
    if(strtol(sample,&end,10)!=12345678L)return 2;
    return atoi("2468")!=2468;
}
#pragma code-name ("CODE")
int entry(void){
    if(mpmap(0))return 5;
    mp_current=0;
    if(convert())return 6;
    *(unsigned char*)0x9f04=1;
    *(unsigned char*)0x9f05=11;
    memcpy((char*)0x9f80,"Runtime OK\n",11);
    putfd();
    return 0;
}
