/* Machine C4, adaptée de contrib/c4/c4.c (GPLv2). */
#include "c4.h"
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
int program(int argc,char **argv){
    int i,a=0,*pc=*(int**)(HEADER+6),*t,*sp,*bp;
    bp=sp=(int*)0xc000;
    *--sp=EXIT; *--sp=PSH; t=sp;
    *--sp=argc; *--sp=(int)argv; *--sp=(int)t;
    for(;;){
    if((u16)sp<0xb820||(u16)sp>0xc000)break;
    if((pc<CODESTART||pc>=(int*)DATASTART)&&pc<(int*)0xbffc)break;
    i=*pc++;
    if((i==DIV||i==MOD)&&!a)break;
    if      (i == LEA) a = (int)(bp + *pc++);                             // load local address
    else if (i == IMM) a = *pc++;                                         // load global address or immediate
    else if (i == JMP) pc = (int *)*pc;                                   // jump
    else if (i == JSR) { *--sp = (int)(pc + 1); pc = (int *)*pc; }        // jump to subroutine
    else if (i == BZ)  pc = a ? pc + 1 : (int *)*pc;                      // branch if zero
    else if (i == BNZ) pc = a ? (int *)*pc : pc + 1;                      // branch if not zero
    else if (i == ENT) { *--sp = (int)bp; bp = sp; sp = sp - *pc++; }     // enter subroutine
    else if (i == ADJ) sp = sp + *pc++;                                   // stack adjust
    else if (i == LEV) { sp = bp; bp = (int *)*sp++; pc = (int *)*sp++; } // leave subroutine
    else if (i == LI)  a = *(int *)a;                                     // load int
    else if (i == LC)  a = *(char *)a;                                    // load char
    else if (i == SI)  *(int *)*sp++ = a;                                 // store int
    else if (i == SC)  a = *(char *)*sp++ = a;                            // store char
    else if (i == PSH) *--sp = a;                                         // push

    else if (i == OR)  a = *sp++ |  a;
    else if (i == XOR) a = *sp++ ^  a;
    else if (i == AND) a = *sp++ &  a;
    else if (i == EQ)  a = *sp++ == a;
    else if (i == NE)  a = *sp++ != a;
    else if (i == LT)  a = *sp++ <  a;
    else if (i == GT)  a = *sp++ >  a;
    else if (i == LE)  a = *sp++ <= a;
    else if (i == GE)  a = *sp++ >= a;
    else if (i == SHL) a = *sp++ << a;
    else if (i == SHR) a = *sp++ >> a;
    else if (i == ADD) a = *sp++ +  a;
    else if (i == SUB) a = *sp++ -  a;
    else if (i == MUL) a = *sp++ *  a;
    else if (i == DIV) a = *sp++ /  a;
    else if (i == MOD) a = *sp++ %  a;
    else if(i==PRTF) a=display(sp+pc[1],pc[1]);
    else if(i==MSET) a=(int)memset((void*)sp[2],sp[1],*sp);
    else if(i==MCMP) a=memcmp((void*)sp[2],(void*)sp[1],*sp);
    else if(i==EXIT) return *sp;
    else break;
    }
    puts80("C4 runtime error");return 2;
}
