/* Pont sans arguments, résultat octet dans A. Les deux ABI partagent
   uniquement les temporaires volatils. */
typedef unsigned char u8;
typedef unsigned int u16;
typedef struct { u16 uid,gid,ruid,rgid; } Owner;
extern Owner owners[], *caller;
extern u8 pid,maxproc;
extern u8 dispatchCall(void),identityCall(void);
#define CALL (*(volatile u8*)0x9f02)
#define publicPid ((u8*)0x037a)

u8 service(void){
    u8 result;
    /* Les deux requêtes ne consultent pas les credentials. Le scheduler
       peut avoir préchargé caller, toujours rétablir le contexte noyau. */
    switch(CALL){
    case 20: result=publicPid[pid]; break;
    case 64: result=maxproc; break;
    default:
        caller=owners+pid;
        switch(CALL){
        case 24:case 47:case 23:case 46:result=identityCall();break;
        default:result=dispatchCall();
        }
    }
    ((volatile u8*)&caller)[0]=0; ((volatile u8*)&caller)[1]=0;
    return result;
}
