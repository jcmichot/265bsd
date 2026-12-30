#include "lib.h"
#include <string.h>
/* Foreground X80 programs only. No simultaneous callbacks. */
unsigned char params[10],countBytes;
unsigned lastArg,targetAPI;
unsigned long answer;
extern void invoke(void);
extern unsigned char entry(Xapi *);
unsigned char launch(void){return entry(os);}

char *ultoa(unsigned long n,char *out,int base){
    char tmp[33];
    unsigned i=0,j=0;
    do {tmp[i++]="0123456789abcdef"[n%base];n/=base;} while(n);
    while(i)out[j++]=tmp[--i];
    out[j]=0;
    return out;
}
char *itoa(int n,char *out,int base){
    if(n<0 && base==10){out[0]='-';utoa(0u-(unsigned)n,out+1,base);}
    else utoa((unsigned)n,out,base);
    return out;
}

/* Decimal immediates and signed source literals need only five digits.
 * Repeated subtraction avoids the 32-bit division library on the 65C02. */
char *utoa(unsigned n,char *out,int base)
{
    static const unsigned places[] = {10000,1000,100,10,1};
    char *p=out;
    if(base!=10)return ultoa(n,out,base);
    for(unsigned i=0;i<5;i++){
        unsigned step=places[i];
        char digit='0';
        while(n>=step){n-=step;digit++;}
        if(digit!='0'||p!=out||i==4)*p++=digit;
    }
    *p=0;
    return out;
}
