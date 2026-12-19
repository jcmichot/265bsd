#include "../abi.h"
#include <stdlib.h>
#include "request.h"
#include "engine.h"
u8 runRE(void){
    if(setjmp(failure))return 2;
    prepare(request->patternText);
#ifndef EXTENDED
    if(request->continuation&&code[0])return 0;
#endif
    if(!accepts(request->subject))return 0;
#ifndef EXTENDED
    request->start=loc1-linebuf;
    request->length=loc2-loc1;
#endif
    return 1;
}
