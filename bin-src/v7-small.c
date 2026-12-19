/* V7 yes, tty, random, factor and primes. See contrib/v7 for the PDP-11
 * sources. Number utilities use unsigned 32-bit integer arithmetic. */
#include "io.h"
extern u8 query(void);
#ifdef CMD_yes
int entry(void){
    char *p=*args?args:"y";
    for(;;)puts65(p);
}
#elif defined(CMD_tty)
int entry(void){
    u8 piped;
    FD=3;query();piped=BUF[0];
    if(strcmp(args,"-s"))puts65(piped?"not a tty":"/dev/console");
    flush();return piped;
}
#elif defined(CMD_true)
int entry(void){return 0;}
#elif defined(CMD_false)
int entry(void){return 1;}
#elif defined(CMD_random)
int entry(void){
    char *s=args,*q,buf[128];
    u16 divisor=2;
    u8 immediate=0,unbuffered=0,n,i,keep=0,begin=1;
    while(*s){
        q=split(s);
        if(!strcmp(s,"-e"))immediate=1;
        else if(!strcmp(s,"-r"))unbuffered=1;
        else if(!(divisor=atoi(s))||divisor>32767)error("usage: random [-er] [divisor]");
        s=q;
    }
    FD=5;query();srand(*(u16*)(BUF+1));
    if(immediate)return rand()%divisor;
    while((n=readbuf(0))!=0){
        memcpy(buf,BUF,n);
        for(i=0;i<n;i++){
            if(begin)keep=!(rand()%divisor);
            if(keep)emit(buf[i]);
            begin=buf[i]==10;
            if(begin&&unbuffered)flush();
        }
    }
    flush();return 0;
}
#else
static u32 parse(char *s){
    char *end;
    u32 v=strtoul(s,&end,10);
    if(*end||*s<'0'||*s>'9')error("positive integer required");
    return v;
}
#ifdef CMD_primes
static u8 prime(u32 n){
    u32 i;
    if(n<2)return 0;
    if(!(n&1))return n==2;
    for(i=3;i<=n/i;i+=2)if(!(n%i))return 0;
    return 1;
}
int entry(void){
    char *p=split(args);
    u32 n=*args?parse(args):2,limit=*p?parse(p):0xffffffffUL;
    for(;n<limit;n++)if(prime(n)){number(n);emit(10);}
    flush();return 0;
}
#else
static void factor(u32 n){
    u32 d=2;
    if(!n)return;
    number(n);emit(':');
    while(d<=n/d){
        if(n%d)d=d==2?3:d+2;
        else{emit(' ');number(d);n/=d;}
    }
    if(n>1){emit(' ');number(n);}
    emit(10);
}
int entry(void){
    char *p=args,*q,buf[128],digits[11];
    u8 n,i,k=0;
    if(*p)while(*p){q=split(p);factor(parse(p));p=q;}
    else{
        while((n=readbuf(0))!=0){
            memcpy(buf,BUF,n);
            for(i=0;i<n;i++){
                if(buf[i]>' '){
                    if(k==10)error("number too long");
                    digits[k++]=buf[i];
                }else if(k){digits[k]=0;factor(parse(digits));k=0;}
            }
        }
        if(k){digits[k]=0;factor(parse(digits));}
    }
    flush();return 0;
}
#endif
#endif
