/* Compile one dialect per binary. Both clients use prepare/accepts. */
#include <setjmp.h>
static jmp_buf failure;
static const char *why;
static void die(const char *msg){
    why=msg;
    longjmp(failure,1);
}
#ifdef EXTENDED
#include "extended.h"
#else
#include "basic.h"
#endif
