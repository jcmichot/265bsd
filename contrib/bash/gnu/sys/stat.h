#ifndef BSD_STAT
#define BSD_STAT
#define S_ISUID 04000
#define S_ISGID 02000
#define S_IFMT 0170000
#define S_IFDIR 0040000
#define S_IFREG 0100000
#define S_IFCHR 0020000
#define S_IFBLK 0060000
#define S_IFIFO 0010000
#include <sys/types.h>
struct stat {
    dev_t st_dev;
    ino_t st_ino;
    mode_t st_mode;
    nlink_t st_nlink;
    uid_t st_uid;
    gid_t st_gid;
    dev_t st_rdev;
    off_t st_size;
    long st_atime,st_mtime,st_ctime;
};
int stat(const char *,struct stat *);
int fstat(int,struct stat *);
int chmod(const char *,mode_t);
int umask(int);
#endif
