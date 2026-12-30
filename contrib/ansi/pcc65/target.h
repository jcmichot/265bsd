#ifdef PCC_BRK32
#include "bridge.h"
#else
#define PCC_WORK 0xa00u
#define PCC_STATE 0x7100u
#define PCC_SOURCE 0xbc00u
#define PCC_SPOOL "/tmp/.pca.i"
#ifdef __PCC65__
#define PROC int
#include "native.h"
#else
#define PROC void
#include "../x80/lib.h"
#endif

#endif
