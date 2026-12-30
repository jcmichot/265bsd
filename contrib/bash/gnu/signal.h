#ifndef BSD_SIGNAL
#define BSD_SIGNAL
#include <sys/types.h>
typedef int sig_atomic_t;
typedef void (*bsd_handler)(int);
#define SIG_DFL ((bsd_handler)0)
#define SIG_IGN ((bsd_handler)1)
#define SIG_ERR ((bsd_handler)-1)
#define SIG_SETMASK 0
#define SIG_BLOCK 1
#define SIG_UNBLOCK 2
#define NSIG 32
#define SIGHUP 1
#define SIGINT 2
#define SIGQUIT 3
#define SIGILL 4
#define SIGTRAP 5
#define SIGABRT 6
#define SIGEMT 7
#define SIGFPE 8
#define SIGKILL 9
#define SIGBUS 10
#define SIGSEGV 11
#define SIGSYS 12
#define SIGPIPE 13
#define SIGALRM 14
#define SIGTERM 15
#define SIGURG 16
#define SIGSTOP 17
#define SIGCONT 18
#define SIGTSTP 19
#define SIGCHLD 20
#define SIGTTIN 21
#define SIGTTOU 22
#define SIGIO 23
#define SIGXCPU 24
#define SIGXFSZ 25
#define SIGVTALRM 26
#define SIGPROF 27
#define SIGWINCH 28
#define SIGINFO 29
#define SIGUSR1 30
#define SIGUSR2 31
struct sigaction { bsd_handler sa_handler; sigset_t sa_mask; int sa_flags; };
bsd_handler signal(int,bsd_handler);
int sigaction(int,const struct sigaction *,struct sigaction *);
int sigprocmask(int,const sigset_t *,sigset_t *);
int sigsuspend(const sigset_t *);
int kill(int,int);
int killpg(int,int);
#define sigemptyset(s) (*(s)=0UL)
#define sigfillset(s) (*(s)=~0UL)
#define sigaddset(s,n) (*(s)|=1UL<<(n))
#define sigdelset(s,n) (*(s)&=~(1UL<<(n)))
#endif
