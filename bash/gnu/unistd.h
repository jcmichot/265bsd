#ifndef BSD_UNISTD
#define BSD_UNISTD
#include <sys/types.h>
unsigned alarm(unsigned);
int gethostname(char *,unsigned);
int setuid(uid_t),setgid(gid_t);
#define STDIN_FILENO 0
#define STDOUT_FILENO 1
#define STDERR_FILENO 2
#define F_OK 0
#define X_OK 1
#define W_OK 2
#define R_OK 4
int mkfifo(const char *,mode_t);
int fcntl(int,int,...);
int dup(int),dup2(int,int),close(int),pipe(int *),isatty(int);
int chdir(const char *),unlink(const char *),access(const char *,int);
int read(int,void *,unsigned),write(int,const void *,unsigned);
int execve(const char *,char **,char **);
int fork(void),getpid(void),getppid(void),getpgrp(void),setpgid(int,int);
int getuid(void),geteuid(void),getgid(void),getegid(void);
int tcsetpgrp(int,int),tcgetpgrp(int);
char *getcwd(char *,unsigned),*ttyname(int);
long lseek(int,long,int);
void _exit(int);
#endif
