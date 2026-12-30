#include "termios.h"
#include "unistd.h"
#include "sys/stat.h"
#include <fcntl.h>
int entry(void){
    struct termios t;
    int g=tcgetpgrp(0),f;
    if(g<=0||tcsetpgrp(1,g)||tcgetpgrp(1)!=g)return 1;
    if(tcgetattr(0,&t))return 2;
    t.c_cc[VERASE]=8;
    if(tcsetattr(0,TCSANOW,&t))return 3;
    t.c_cc[VERASE]=0;
    if(tcgetattr(0,&t)||t.c_cc[VERASE]!=8)return 4;
    if(tcflow(1,TCOOFF)||tcflow(1,TCOON))return 5;
    if(umask(077)!=022)return 6;
    f=open("/private",O_WRONLY|O_EXCL|O_CREAT,0666);
    if(f<0||close(f))return 7;
    return write(1,"TTY OK\n",7)!=7;
}
