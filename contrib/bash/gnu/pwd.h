#ifndef BSD_PASSWD
#define BSD_PASSWD
#include <sys/types.h>
struct passwd { char *pw_name,*pw_passwd; uid_t pw_uid; gid_t pw_gid; char *pw_gecos,*pw_dir,*pw_shell; };
struct passwd *getpwnam(const char *), *getpwuid(uid_t), *getpwent(void);
void endpwent(void),setpwent(void);
#endif
