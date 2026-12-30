#include "brk32.h"
#define PARAM(index) (*(unsigned *)(0x9f10u+2*(index)))
int fork(void){
    unsigned char id=mpfork();
    return id==255?-1:id;
}
int execve(const char *path, char *const argv[], char *const envp[]){
    PARAM(0)=(unsigned)path;
    PARAM(1)=(unsigned)argv;
    PARAM(2)=(unsigned)envp;
    mpexec();
    return -1;  /* success replaces this entire process */
}
int overlay(unsigned index){
    if(index>=60)return -1;
    return mpmap((unsigned char)index)?-1:0;
}
