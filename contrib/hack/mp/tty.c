/* MP1 consoles are character devices. Readline switches ECHO and
 * ICANON off, so preserve the flags separately in each forked image. */
#include "abi.h"
#include "unistd.h"
#include "termios.h"
static struct termios state={ICRNL,0,CS8,ISIG|ECHO|ICANON,{4,0,127,21,3,28,1,0}};
static byte stopped;

int tcgetattr(int fd,struct termios *t){
    if(!isatty(fd))return failure(EBADF);
    memcpy(t,&state,sizeof(state));
    return 0;
}
int tcsetattr(int fd,int action,const struct termios *t){
    if(!isatty(fd))return failure(EBADF);
    if(action!=TCSANOW&&action!=TCSADRAIN)return failure(EINVAL);

    memcpy(&state,t,sizeof(state));
    return 0;
}
int tcflow(int fd,int action){
    if(!isatty(fd))return failure(EBADF);
    if(action!=TCOOFF && action!=TCOON)return failure(EINVAL);
    stopped=action==TCOOFF;
    return 0;
}
int tty_paused(int fd){return stopped&&isatty(fd);}
int tty_input(int fd,int c){
    unsigned char k=c;
    if(!isatty(fd))return c;
    if(state.c_iflag&ISTRIP)k&=127;
    if(k=='\r'&&(state.c_iflag&ICRNL))k='\n';
    else if(k=='\n'&&(state.c_iflag&INLCR))k='\r';
    if(state.c_lflag&ECHO)write(1,&k,1);
    return k;
}
int tcgetpgrp(int fd){
    if((unsigned)fd>=8)return failure(EBADF);
    ARG=7;COUNT=fd;
    return checked(91,EBADF);
}
int tcsetpgrp(int fd,int group){
    if((unsigned)fd>=8)return failure(EBADF);
    if(group<1||group>254)return failure(EINVAL);
    ARG=8;COUNT=fd;DATA[0]=group;
    return checked(91,ESRCH);
}

#ifdef GNU_TTY
/* The guest has a private page at $9e00. Bytes 0..31 hold pending
 * signals. Keep a canonical input line above that bitmap. */
#define LINE ((byte *)0x9e20)
static byte first,last;
int canonical(int fd){
    return (state.c_lflag&ICANON) && fd==0 && isatty(fd);
}
int line_read(byte *out,unsigned count){
    int n;
    byte c;
    if(first==last){
        first=last=0;
        while(last<224){
            ARG=0;
            COUNT=1;
            n=checked(3,EIO);
            if(n<=0){
                if(!last)return n;
                break;
            }
            c=DATA[0];
            if(c==state.c_cc[VEOF])break;
            if(c==state.c_cc[VERASE]||c==8||c==state.c_cc[VKILL]){
                while(last){
                    --last;
                    if(state.c_lflag&ECHO)write(1,"\b \b",3);
                    if(c!=state.c_cc[VKILL])break;
                }
                continue;
            }
            c=tty_input(0,c);
            LINE[last++]=c;
            if(c=='\n'||(c&&c==state.c_cc[VEOL]))break;
        }
    }
    if(count>last-first)count=last-first;
    memcpy(out,LINE+first,count);
    first+=count;
    return count;
}
#endif
