#include <stdio.h>
#include <stdlib.h>
#include <string.h>
main()
{
    char s[15];
    strcpy(s,"V");
    strcat(s,"7");
    strncpy(s+2,"unix",5);
    strncat(s,"OK",2);
    printf("%s %d %d %d %d %d\n",s,strlen(s),strcmp(s,"V7unixOK"),
        strncmp(s,"V7",2),abs(-3),atoi(" -42"));
}
