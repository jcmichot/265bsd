#define STDIN_FILENO 0
#define STDOUT_FILENO 1
#define STDERR_FILENO 2
#ifdef __PCC65__
extern int open(),close(),read(),write(),creat(),unlink();
extern int alarm();
extern unsigned sleep();
extern int mkdir(),rmdir(),dup(),pipe(),kill(),isatty(),swab();
extern char **envptr();
#define environ (envptr())
extern int execve(),dup2(),getpgrp(),setpgid(),killpg(),waitpid(),mkfifo();
extern int fork(),getpid(),getppid(),wait(),sync();
extern int brk();
extern char *sbrk();
#endif
