#include "service.c"
typedef struct { u16 uid,gid; char name[12],home[20]; u16 extra[4]; } Identity;
extern Identity identities[];
extern u8 suDepth;
#define DATA ((u8*)0x9f80)
#define ARG (*(volatile u8*)0x9f04)
#define ERROR 255
extern void copyGroups(void);
u8 identityCall(void){
    u8 *o=(u8*)caller;
    u8 op=CALL;
    u8 i=op>=46?2:0;
    u8 lo=o[i+4],hi=o[i+5];
    if(op==23||op==46){
        u8 a=ARG,b=*(volatile u8*)0x9f05;
        if(b>=128 || ((o[0]|o[1]) && (a!=lo || b!=hi)))return ERROR;
        o[i]=o[i+4]=a;
        o[i+1]=o[i+5]=b;
        return 0;
    }
    DATA[0]=o[i];
    DATA[1]=o[i+1];
    ARG=hi;
    if(op==47)copyGroups();
    return ((u8*)caller)[CALL>=46?6:4];
}
