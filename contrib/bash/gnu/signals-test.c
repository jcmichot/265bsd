#include "signal.h"
#include "unistd.h"
#include "abi.h"
extern byte __fastcall__ bsd_call(byte call);
extern unsigned char putfd(void);
static int received;
static void capture(int n){received+=n;}
int getpid(void){return brk65(20);}
int kill(int pid,int n){
    ARG=pid;COUNT=n;
    return bsd_call(37);
}
int entry(void){
    sigset_t mask;
    if(signal(SIGUSR1,capture)==SIG_ERR)return 1;
    sigemptyset(&mask);
    sigaddset(&mask,SIGUSR1);
    if(sigprocmask(SIG_BLOCK,&mask,0))return 2;
    if(kill(getpid(),SIGUSR1)||received)return 3;
    if(sigprocmask(SIG_UNBLOCK,&mask,0)||received!=SIGUSR1)return 4;
    if(kill(getpid(),SIGUSR1)||received!=2*SIGUSR1)return 5;
    if(signal(SIGUSR1,SIG_IGN)!=capture)return 6;
    if(kill(getpid(),SIGUSR1)||received!=2*SIGUSR1)return 7;
    ARG=1;COUNT=11;
    memcpy(DATA,"Signals OK\n",11);
    putfd();
    return 0;
}
