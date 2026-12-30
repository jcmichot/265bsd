#ifndef BSD_TERMIOS
#define BSD_TERMIOS
#define TCSADRAIN 1
struct termios { unsigned c_iflag,c_oflag,c_cflag,c_lflag; unsigned char c_cc[16]; };
int tcgetattr(int,struct termios *);
int tcsetattr(int,int,const struct termios *);
#define VEOF 0
#define VEOL 1
#define VERASE 2
#define VKILL 3
#define VINTR 4
#define VQUIT 5
#define VMIN 6
#define VTIME 7
#define ECHO 1
#define ICANON 2
#define ISIG 4
#define ICRNL 8
#define INLCR 16
#define CSIZE 48
#define CS8 48
#define ISTRIP 64
#define IXON 128
#define TCSANOW 0
#define INPCK 256
#define ECHOK 512
#define ECHONL 1024
#define PARENB 2048
#define TCOOFF 0
#define TCOON 1
int tcflow(int,int);
#endif
