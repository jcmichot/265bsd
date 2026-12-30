#ifndef BSD65_MP_CALL_H
#define BSD65_MP_CALL_H
#include "mp.h"
/* Keep this gate in CODE. A nested call can displace the caller, so the
 * previous module must be back in the window before returning to it. */
typedef long (*mpfunc)(void);
static unsigned char activeBank=255;
static void selectBank(unsigned char id){
    if(activeBank==id)return;
    if(mpmap(id))error("bank read failed");
    activeBank=id;
}
static long bankCall(unsigned char id,mpfunc fn){
    unsigned char parent=activeBank;
    long result;
    selectBank(id);
    result=fn();
    if(parent!=255)selectBank(parent);
    return result;
}
#endif
