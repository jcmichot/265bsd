/* V7 directory cursors are per stream. The kernel returns one entry
 * per call, so two simultaneous glob walks do not share an offset. */
#include "abi.h"
#include "unistd.h"
#include "sys/stat.h"
#include "dirent.h"
#include <stdlib.h>
#include <stdarg.h>
struct bsd_dir {
    char name[48];
    unsigned long offset;
    struct dirent result;
};

DIR *opendir(const char *name){
    struct stat st;
    DIR *dir;
    if(stat(name,&st)||(st.st_mode&S_IFMT)!=S_IFDIR)return 0;
    if(bsd_path(name))return 0;
    dir=malloc(sizeof(DIR));
    if(dir){
        dir->offset=0;
        strcpy(dir->name,PATH);
    }
    return dir;
}
struct dirent *readdir(DIR *dir){
    if(!dir||bsd_path(dir->name))return 0;
    ARG=2;COUNT=0;*(unsigned long*)DATA=dir->offset;
    if(checked(91,EIO)!=1)return 0;
    dir->offset=*(unsigned long*)DATA;
    dir->result.d_ino=*(unsigned*)(DATA+4);
    strcpy(dir->result.d_name,(char*)DATA+6);
    return &dir->result;
}
void rewinddir(DIR *dir){dir->offset=0;}
int closedir(DIR *dir){free(dir);return 0;}
