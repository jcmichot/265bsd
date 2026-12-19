#define NULL 0
#ifdef __PCC65__
extern int strlen(),strcmp(),strncmp(),memcmp();
extern char *strcpy(),*strcat(),*strncpy(),*strncat();
extern char *index(),*rindex(),*strrchr(),*strstr();
extern char *strchr(),*memcpy(),*memset();
#endif
