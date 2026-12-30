#include <sys/dir.h>
#include <stdio.h>
#include <string.h>
show(p)
struct direct *p;
{
    printf("%d %d %s\n",sizeof(struct direct),p->d_ino,p->d_name);
}
main()
{
    struct direct d;
    d.d_ino=42;
    strcpy(d.d_name,"kernel");
    show(&d);
}
