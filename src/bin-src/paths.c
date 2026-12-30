/* Les noms sont transmis au noyau par la fenêtre PATH. */
#include "io.h"
extern u8 pathop(void);
int entry(void) {
    if(!*args||strlen(args)>47)error("BAD NAME");
    strcpy(PATH,args);
#ifdef CMD_mkdir
    FD=1;
#elif defined(CMD_rmdir)
    FD=2;
#else
    FD=0;
#endif
    if(pathop())error("READ ONLY");
#ifdef CMD_rm
    puts65("REMOVED");flush();
#endif
    return 0;
}
