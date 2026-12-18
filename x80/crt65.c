/* Bibliothèque de calcul 16 bits pour les programmes générés par cc.
 * Les appels et les branchements sont du code 65C02. La pile des données
 * descend depuis $BFFF. La pile matérielle reste réservée aux JSR et RTS.
 * Affichage issu de c4rt.c (GPLv2, voir contrib/c4). */
#include "lib.h"
#include <setjmp.h>
static int a,*sp,*bp;
static u8 depth;
static jmp_buf done;
static void fault(void){
    puts80("native: arithmetic or stack error");
    longjmp(done,2);
}
static int display(int *arg,int count){
    char *fmt;
    int val;
    if(!count)return -1;
    fmt=(char*)*--arg;
    while(*fmt){
        if(*fmt!='%'){putchar(*fmt++);continue;}
        if(*++fmt=='%'){putchar(*fmt++);continue;}
        if(!--count)return -1;
        val=*--arg;
        switch(*fmt++){
        case 'd': if(val<0){putchar('-');val=-val;}
        case 'u': dec80((u16)val,1);break;
        case 's': outs((char*)val);break;
        case 'c': putchar(val);break;
        default: return -1;
        }
    }
    return 0;
}
void rtIMM(int n){a=n;}
void rtENT(int n){
    if(++depth>24)fault();
    if(sp-n<(int*)0xb830)fault();
    *--sp=0;
    *--sp=(int)bp;
    bp=sp;
    sp-=n;
}
void rtLEV(void){depth--;sp=bp;bp=(int*)*sp++;sp++;}
void rtADJ(int n){sp+=n;}
void rtLEA(int n){a=(int)(bp+n);}
void rtLI(void){a=*(int*)a;}
void rtLC(void){a=*(char*)a;}
void rtSI(void){*(int*)*sp++=a;}
void rtSC(void){a=*(char*)*sp++=a;}
void rtPSH(void){if(sp<=(int*)0xb810)fault();*--sp=a;}
void rtOR(void){a=*sp++|a;}
void rtXOR(void){a=*sp++^a;}
void rtAND(void){a=*sp++&a;}
void rtEQ(void){a=*sp++==a;}
void rtNE(void){a=*sp++!=a;}
void rtLT(void){a=*sp++<a;}
void rtGT(void){a=*sp++>a;}
void rtLE(void){a=*sp++<=a;}
void rtGE(void){a=*sp++>=a;}
void rtSHL(void){a=*sp++<<a;}
void rtSHR(void){a=*sp++>>a;}
void rtADD(void){a=(*sp++) + a;}
void rtSUB(void){a=*sp++-a;}
void rtMUL(void){a=*sp++*a;}
void rtDIV(void){if(!a)fault();a=*sp++/a;}
void rtMOD(void){if(!a)fault();a=*sp++%a;}
void rtPRTF(int n){a=display(sp+n,n);}
void rtMSET(void){a=(int)memset((void*)sp[2],sp[1],*sp);}
void rtMCMP(void){a=memcmp((void*)sp[2],(void*)sp[1],*sp);}
void rtEXIT(void){a=*sp;longjmp(done,1);}
u8 rtTRUE(void){return a!=0;}
int program(int argc,char **argv){
    int status;
    void (*main65)(void)=*(void(**)(void))0x96fe;
    memcpy((char*)0x7500,(char*)0x9700,256);
    bp=sp=(int*)0xc000;
    *--sp=argc;
    *--sp=(int)argv;
    status=setjmp(done);
    if(!status)main65();
    return status==2?2:a;
}
