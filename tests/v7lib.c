#include <time.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <l3.h>
main()
{
    char *s;
    long stamp,now;
    char data[8], out[8];
    char a[8],b[8];
    int fd[2],d;
    s="banana";
    if(index(s,'a')!=s+1 || rindex(s,'a')!=s+5){puts80("result 1");return 1;}
    swab("abcdef",out,6);
    if(memcmp(out,"badcfe",6)){puts80("result 2");return 2;}
    memcpy(a,"ABCxDEFx",8);a[3]=0;a[7]=0;
    ltol3(data,a,2);
    l3tol(b,data,2);
    if(memcmp(a,b,8)){puts80("result 3");return 3;}
    if(atol("  -987654")!=-987654L){puts80("result 4");return 4;}
    srand(1);
    if(rand()!=16838 || rand()!=5758){puts80("result 5");return 5;}
    puts80("v7 math OK");
    if(!isatty(0)){puts80("result 6");return 6;}
    if(mkdir("/tmp/libdir",0755)||rmdir("/tmp/libdir")){puts80("result 7");return 7;}
    d=dup(1);
    if(d<0 || close(d)){puts80("result 8");return 8;}
    if(pipe(fd)){puts80("result 9");return 9;}
    if(write(fd[1],"abc",3)!=3){puts80("result 10");return 10;}
    if(read(fd[0],out,3)!=3 || memcmp(out,"abc",3)){puts80("result 11");return 11;}
    close(fd[0]);close(fd[1]);
    if(kill(getpid(),0)){puts80("result 12");return 12;}
    stamp=0L;now=time(&stamp);
    if(now!=-1L && stamp!=now){puts80("result 13");return 13;}
    if(alarm(30)!=0 || alarm(0)<=0){puts80("result 14");return 14;}
    if(sleep(1)){puts80("result 15");return 15;}
    if(now==-1L)puts80("no RTC");else puts80("RTC OK");
    puts80("v7 syscalls OK");
    {puts80("result 0");return 0;}
}
