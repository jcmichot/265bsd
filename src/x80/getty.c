/* V7 getty role on the selected Apple console. The monitor supplies a
 * writable line buffer at boot and loads the login overlay on return. */
#include "lib.h"
#define GETTY_WAIT
#include "console_auth.h"
int program(int argc,char **argv)
{
    char name[32];
    u8 i;
    if(argc!=1 || *os->capture || *os->destination)return 1;
    putchar(10);
    outs("login: ");
    if(!read_field(name,sizeof(name),1))return 1;
    for(i=0;name[i];i++)if(name[i]<=' ' || name[i]==':')return 1;
    os->arguments=os->consoleLine;
    strcpy(os->arguments,name);
    os->command="/bin/login";
    os->monitor->m->refresh=7;
    return 0;
}
