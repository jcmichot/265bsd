/* Exercise both bytes of the bank index, double indirect reads and a
 * rejected mapping without corrupting the current window. */
#include "io.h"
#include "mp.h"
#pragma code-name ("MP0")
static unsigned first(void){ return 0x1234; }
#pragma code-name ("MP31")
static unsigned edge(void){ return 0x2345; }
#pragma code-name ("MP32")
static unsigned next(void){ return 0x3456; }
#pragma code-name ("MP256")
static unsigned last(void){ mpyield(); return 0x4567; }
#pragma code-name ("CODE")
int entry(void){
    if(mpmap16(0)||first()!=0x1234)error("bank zero");
    if(mpmap16(31)||edge()!=0x2345)error("bank 31");
    if(mpmap16(32)||next()!=0x3456)error("bank 32");
    if(mpmap16(256)||last()!=0x4567)error("bank 256");
    if(mpmap16(257)!=255||last()!=0x4567)error("bank range");
    puts65("MP1 bank 256 OK");
    flush();
    return 0;
}
