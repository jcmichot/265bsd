#ifndef _CONFIG_H_
#define _CONFIG_H_
#include "config-top.h"
#define SHELL 1
#define PROGRAM "bash"
#define CONF_HOSTTYPE "65c02"
#define CONF_OSTYPE "265bsd"
#define CONF_MACHTYPE "65c02-apple-265bsd"
#define CONF_VENDOR "apple"
#define PROTOTYPES 1
#define STDC_HEADERS 1
#define HAVE_STDARG_H 1
#define HAVE_SYS_WAIT_H 1
#define HAVE_STRING_H 1
#define HAVE_UNISTD_H 1
#define HAVE_VPRINTF 1
#define HAVE_STRERROR 1
#define HAVE_STRCASECMP 1
#define HAVE_STRSIGNAL 1
#define HAVE_GETCWD 1
#define HAVE_STRINGIZE 1
#define HAVE_DUP2 1
#define HAVE_TIMEVAL 1
#define HAVE_TERMIOS_H 1
#define HAVE_TCGETATTR 1
#define HAVE_WAITPID 1
#define HAVE_SETPGID 1
#define HAVE_POSIX_SIGNALS 1
#define HAVE_SYS_TIME_H 1
#define HAVE_SYS_TIMES_H 1
#define HAVE_DIRENT_H 1
#define _POSIX_VERSION 199009L
#define RETSIGTYPE void
#define GETGROUPS_T int
#define HAVE_STRCHR 1
#define HAVE_STRPBRK 1
#define HAVE_BCOPY 1
#define HAVE_BZERO 1
#define HAVE_GETHOSTNAME 1
#define HAVE_KILLPG 1
#define HAVE_MKFIFO 1
/* cc65 stdio is unbuffered. Use the GNU no-buffer path. */
#define HAVE_SNPRINTF 1
#define HAVE_ASPRINTF 1
#define PREFER_STDARG 1
#define USE_VARARGS 1
#define HAVE_LOCALE_H 1
#define HAVE_SETLOCALE 1
#define DEFAULT_MAIL_DIRECTORY "/var/mail"
#define YYINITDEPTH 24
#define YYMAXDEPTH 256
#include <unistd.h>
#include <time.h>
int zcatfd(int,int,char *);
void internal_error(const char *,...);
void bcopy(const void *,void *,unsigned);
#define JOB_CONTROL 1
#define PROGRAMMABLE_COMPLETION 1
#define HAVE_STDLIB_H 1
#define HAVE_LIMITS_H 1
#define HAVE_GETPGRP 1
#define GETPGRP_VOID 1
#define F_SETFD 2
#define F_GETFD 1
#define F_DUPFD 0
#define F_GETFL 3
#define F_SETFL 4
#define VOID_SIGHANDLER 1
#define ECHILD 40
#define ESRCH 41
#define EPERM 42
#define READLINE 1
#define HISTORY 1
#define BANG_HISTORY 1
#define ALIAS 1
#define PUSHD_AND_POPD 1
#define BRACE_EXPANSION 1
#define RESTRICTED_SHELL 1
#define PROCESS_SUBSTITUTION 1
#define PROMPT_STRING_DECODE 1
#define SELECT_COMMAND 1
#define COMMAND_TIMING 1
#define ARRAY_VARS 1
#define EXTENDED_GLOB 1
#define COND_COMMAND 1
#define ARITH_FOR_COMMAND 1
#define DPAREN_ARITHMETIC 1
#define HELP_BUILTIN 1
#define PATH_MAX 155
#define MAXPATHLEN 156
#define SIZEOF_INT 2
#define SIZEOF_LONG 4
#define SIZEOF_CHAR_P 2
#include "config-bot.h"
#endif
