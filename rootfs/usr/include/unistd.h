#define STDIN_FILENO 0
#define STDOUT_FILENO 1
#define STDERR_FILENO 2
#ifdef __PCC65__
extern int open(),close(),read(),write(),creat(),unlink();
extern int fork(),getpid(),getppid(),wait(),sync();
#endif
