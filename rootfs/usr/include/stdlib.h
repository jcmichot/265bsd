#ifdef __PCC65__
#define NULL 0
#else
int abs(int n){if(n<0)return -n;return n;}
#endif
#ifdef __PCC65__
extern char *malloc();
extern int free();
extern int abs(),atoi(),exit();
#endif
