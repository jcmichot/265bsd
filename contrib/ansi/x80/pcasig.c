/* Reserve free compiler frames using the reference faralloc allocator.
 * Called once, with the frozen source spool; no V7 file is allocated
 * here. The parser materialises signature records on demand. */
#include "../pcc65/target.h"
#include <string.h>
#include <setjmp.h>
#define PAGE_ERROR error
static jmp_buf abortReserve;
static void error(char *s){puts80(s);longjmp(abortReserve,1);}
#include "../pcc65/pages.h"
#include "faralloc.h"
#define SIGRAM (*(u8*)(PCC_STATE+0x4bcu))
#define SIGFRAMES ((u8*)PCC_WORK)
int program(int argc,char **argv)
{
    Store65 store;
    u8 i,freeBanks,wanted;
    (void)argc;(void)argv;
    SIGRAM=0;
    if(setjmp(abortReserve)){freePages();return 1;}
    if(STORE->count<STORE->ram){
        freeBanks=(STORE->ram-STORE->count)>>4;
        /* A source page can contain several small prototypes. Reserve
         * in proportion to source size, retaining at least half the
         * free banks for the paged IR. V7 remains the overflow store. */
        wanted=(STORE->count+5)/6;
        if(wanted>(freeBanks+1)/2)wanted=(freeBanks+1)/2;
        if(wanted){
            wanted<<=4;
            STORE->ram-=wanted;
            farinit(1+(STORE->ram>>4));
            faropen(&store,"/tmp/.pca.sig",SIGFRAMES,wanted);
            for(i=0;i<wanted;i++)faralloc(&store);
            SIGRAM=store.ram;
        }
    }
    os->command=STORE->count>=8?"/lib/pca16":"/lib/pca1";
    os->arguments[1]=' ';
    os->monitor->m->refresh=7;
    return 0;
}
