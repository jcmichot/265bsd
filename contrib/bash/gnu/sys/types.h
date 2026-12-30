#ifndef BSD_GNU_TYPES
#define BSD_GNU_TYPES
#include <stddef.h>
#include <stdint.h>
typedef int pid_t;
typedef int uid_t;
typedef int gid_t;
typedef int mode_t;
typedef int ssize_t;
typedef unsigned int ino_t;
typedef unsigned int dev_t;
typedef unsigned int nlink_t;
#ifndef _HAVE_off_t
#define _HAVE_off_t
typedef long off_t;
#endif
typedef unsigned long sigset_t;
#endif
