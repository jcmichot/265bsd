#include "stream.h"
static u8 connect4(u8 *ip,u16 port){
    memcpy(remoteIP,ip,4);
    return operate(OPEN4,CTRL,0,port);
}
static u8 sendbuf(const char *p,u16 n){
    return operate(SEND4,CTRL,(void*)p,n);
}
static u8 sendstr(const char *s){return sendbuf(s,strlen(s));}
static u16 readRing(u8 *out,u16 n){n=operate(READ4,CTRL,out,n);if(!n)rs_failed=1;return n;}
#define command(op) operate(CLOSE4,CTRL,0,0)
