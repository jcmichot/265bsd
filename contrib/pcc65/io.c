#include <stdio.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
main()
{
    char b[12];
    int fd,n;
    fd=creat("/tmp/v7test",0644);
    if(fd<0) return 1;
    write(fd,"BSD65",5);
    close(fd);
    fd=open("/tmp/v7test",O_RDONLY);
    n=read(fd,b,10);
    close(fd);
    if(n!=5) return 2;
    b[n]=0;
    printf("%s %d %x %o\n",b,-123,255,64);
    return 0;
}
