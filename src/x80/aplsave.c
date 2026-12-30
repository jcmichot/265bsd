#include "lib.h"
#include "aplsave.h"
Xapi *os;
#include "aplpages.h"
#include "apltxtblock.h"
#define APPLE_SAVE
#include "proput.h"
u8 overlayMain(void){
    os=JOB->api;
    if(!proTarget(JOB->path))return 0;
    JOB->slot=MSLOT;
    return proSave(JOB->path,0,0,0);
}
