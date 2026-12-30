/* Coalesce repeated deliveries and call the GNU handlers at safe points.
 * The kernel currently offers five catchable signals through BRK 48. */
#include "abi.h"
#include "signal.h"
#include "unistd.h"
extern volatile byte caught[NSIG];
extern void notify(void);
static struct sigaction action[NSIG];
static sigset_t blocked;
static byte delivering;
static byte saved[252];

static void dispatch(void){
    int n;
    sigset_t before;
    if(delivering || !caught[0])return;
    caught[0]=0;
    for(n=1;n<NSIG;n++){
        if(!caught[n])continue;
        if(blocked&(1UL<<n)){caught[0]=1;continue;}
        caught[n]=0;
        if(!action[n].sa_handler || action[n].sa_handler==SIG_IGN)continue;
        delivering=1;
        before=blocked;
        blocked|=action[n].sa_mask|(1UL<<n);
        /* A handler can issue its own system calls. Keep the interrupted
         * result and its argument/data area intact until the caller resumes. */
        memcpy(saved,(void*)0x9f04,sizeof(saved));
        action[n].sa_handler(n);
        memcpy((void*)0x9f04,saved,sizeof(saved));
        blocked=before;
        delivering=0;
    }
}

byte __fastcall__ bsd_call(byte call){
    byte result=brk65(call);
    if(caught[0])dispatch();
    return result;
}

static unsigned installed[NSIG];
int sigaction(int n,const struct sigaction *next,struct sigaction *previous){
    unsigned target;
    if(n<=0 || n>=NSIG)return failure(EINVAL);
    if(previous)memcpy(previous,&action[n],sizeof(*previous));
    if(!next)return 0;
    if(n==SIGKILL || n==SIGSTOP || next->sa_handler==SIG_ERR)return failure(EINVAL);
    if(n==SIGINT||n==SIGTERM||n==SIGALRM||n==SIGUSR1||n==SIGUSR2){
        /* All GNU handlers share notify. Always update the private
         * action below, even when the kernel entry remains identical.
         * Store target+1 so an inherited default is initially unknown. */
        target = (unsigned)next->sa_handler > 1 ?
            (unsigned)notify : (unsigned)next->sa_handler;
        if (installed[n] != target+1) {
            ARG=n;
            *(unsigned *)DATA=target;
            if(brk65(48))return failure(EINVAL);
            installed[n]=target+1;
        }
    }else if(next->sa_handler!=SIG_DFL)return failure(ENOSYS);
    memcpy(&action[n],next,sizeof(*next));
    if(next->sa_handler==SIG_IGN)caught[n]=0;
    return 0;
}

int sigprocmask(int how,const sigset_t *set,sigset_t *old){
    sigset_t mask=set?*set:0;
    if(old)*old=blocked;
    if(!set)return 0;
    switch(how){
        case SIG_BLOCK:blocked|=mask;break;
        case SIG_UNBLOCK:blocked&=~mask;break;
        case SIG_SETMASK:blocked=mask;break;
        default:return failure(EINVAL);
    }
    sigdelset(&blocked,SIGSTOP);
    sigdelset(&blocked,SIGKILL);
    dispatch();
    return 0;
}

bsd_handler signal(int n,bsd_handler fn){
    struct sigaction next,old;
    memset(&next,0,sizeof(next));
    next.sa_handler=fn;
    if(sigaction(n,&next,&old))return SIG_ERR;
    return old.sa_handler;
}
int raise(int n){return kill(getpid(),n);}
char *strsignal(int n){
    static char *names[]={
        "Signal 0","Hangup","Interrupt","Quit","Illegal instruction","Trace trap",
        "Abort","EMT","Arithmetic exception","Killed","Bus error","Segmentation fault",
        "Bad system call","Broken pipe","Alarm","Terminated","Urgent I/O","Stopped",
        "Continued","Terminal stop","Child status changed","Terminal input","Terminal output",
        "I/O possible","CPU limit","File size limit","Virtual timer","Profiling timer",
        "Window changed","Information","User signal 1","User signal 2"
    };
    return (unsigned)n<NSIG?names[n]:"Unknown signal";
}
