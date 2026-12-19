#define WNOHANG 1
#define WEXITSTATUS(s) (((s) >> 8) & 255)
extern int waitpid(),wait();
