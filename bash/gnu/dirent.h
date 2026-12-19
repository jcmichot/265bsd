#ifndef BSD_DIRENT
#define BSD_DIRENT
struct dirent { unsigned d_ino; char d_name[16]; };
typedef struct bsd_dir DIR;
DIR *opendir(const char *);
struct dirent *readdir(DIR *);
int closedir(DIR *);
void rewinddir(DIR *);
#endif
