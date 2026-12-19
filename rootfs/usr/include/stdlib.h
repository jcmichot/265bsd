#ifdef __PCC65__
#define NULL 0
#else
int abs(int n){if(n<0)return -n;return n;}
#endif
#ifdef __PCC65__
extern char *getenv();
extern int putenv(),setenv(),unsetenv();
extern char *malloc(), *calloc(), *realloc();
extern int free();
extern long atol();
extern int rand(),srand();
extern int abs(),atoi(),exit();
#endif
