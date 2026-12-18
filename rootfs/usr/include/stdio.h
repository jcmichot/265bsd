#ifdef __PCC65__
#define BUFSIZ 512
#define EOF -1
#define NULL 0
#define stdin 0
#define stdout 1
#define stderr 2
#else
int puts(char *s){printf("%s\n",s);return 0;}
int putchar(int c){printf("%c",c);return c;}
#endif
#ifdef __PCC65__
extern int puts(),putchar(),getchar(),printf();
#endif
