/* Sequential and fixed-length text operations share one overlay. */
#include "lib.h"
#include "aplsave.h"
Xapi *os;
static char *path,*prefix;
#include "aplpath.h"
#include "apltext.h"
/* The two vectors live at the end of the mirrored gate. A paused
 * overlay has no pending disk operation and owns no kernel lock. */
#define nextRequest() ((u8 (*)(void))0xb7fa)()
#define replayRequest() ((void (*)(void))0xb7fd)()
/* Let the bridge replace this overlay directly with the native writer.
 * The resident parser will only be restored after the last stage. */
static u16 cachedModule(u8 slot,char *name){
    u16 *files=JOB->modules;
    if(!files[slot])files[slot]=vol->find(name);
    return files[slot];
}
static u8 chainWriter(u8 kind){
    JOB->slot=MSLOT;
    strcpy(JOB->path,path);
    JOB->kind=kind;
    JOB->writer=cachedModule(kind,kind==4?"/lib/apldos":"/lib/aplsave");
    JOB->index=cachedModule(kind==4?6:5,kind==4?"/lib/apldir":"/lib/aplindex");
    return JOB->writer&&JOB->index?7:0;
}
u8 overlayMain(void){
    u8 status,first,second;
    char *arg;
    os=JOB->api;
    path=JOB->name;
    prefix=JOB->prefix;
    for(;;){
        status=textCommand();
        if(status==2||status==4)return chainWriter(status);
        if(status!=6||*SECTOR_IO||!strcmp(JOB->verb,"CLOSE"))return status;
        if(nextRequest())return 6;
        arg=JOB->verb;
        /* Forward non-text requests intact to the resident parser. */
        first=arg[0]&0xdf;
        second=arg[1]&0xdf;
        if(first>2&&first!='W'&&first!='O'&&first!='A'&&
           !(first=='R'&&second=='E')&&!(first=='C'&&second=='L')&&
           !(first=='P'&&second=='O')){
            replayRequest();
            return 6;
        }
        while(*arg&&*arg!=' '){if(*arg>='a'&&*arg<='z')*arg-=32;arg++;}
        if(*arg)*arg++=0;
        while(*arg==' ')arg++;
        JOB->arg=arg;
        JOB->text=0;
        *os->drive=0;
    }
}
