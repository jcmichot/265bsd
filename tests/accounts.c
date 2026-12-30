#include <pwd.h>
#include <grp.h>
char line[256];
main()
{
    struct passwd *p;
    struct group *g;
    char **m;
    setpwent();
    setgrent();
    p=getpwent();
    if (!p) return puts("FAIL pw");
    if (strcmp(p->pw_name,"root")) return puts("FAIL name");
    if (p->pw_uid || p->pw_gid) return puts("FAIL ids");
    g=getgrent();
    if (!g) return puts("FAIL gr");
    m=g->gr_mem;
    if (strcmp(*m,"root")) return puts("FAIL members");
    if (strcmp(p->pw_shell,"/bin/sh")) return puts("FAIL shell");
    g=getgrent();
    if (!g || g->gr_gid!=20) return puts("FAIL next");
    endgrent();
    endpwent();
    if (!getpwnam("root")) return puts("FAIL getpwnam");
    if (!getpwuid(0)) return puts("FAIL getpwuid");
    if (!getgrnam("wheel")) return puts("FAIL getgrnam");
    if (!getgrgid(20)) return puts("FAIL getgrgid");
    if (getpwnam("nobody")) return puts("FAIL absent");
    if (getpw(0,line)) return puts("FAIL getpw");
    if (strncmp(line,"root:",5)) return puts("FAIL raw");
    puts("ACCOUNTS PASS");
    return 0;
}
