#include <sys/types.h>
#define WNOHANG 1
#define WUNTRACED 2
int waitpid(pid_t,int *,int);
int wait(int *);
#define WEXITSTATUS(s) (((unsigned)(s)>>8)&255)
