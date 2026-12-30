/* The command overlay passes the resolved address separately from the
 * HTTP authority. Keep the original host for virtual hosting. */
#define RX ((char*)0xb000)
#define TX ((char*)0xb100)
static char *loginName,*password;
static u8 sendtext(const char *s){
    strcat(LINE,s);
    return 1;
}
#include "basic.inc"
int program(int ac,char **av){
    char *end,*port;
    u32 service=80;
    u8 ok;
    int i;
    if((ac!=5&&ac!=7)||!*os->cs||!parse(av[1],host))return 2;
    for(i=2;i<ac;i++)
        if(strlen(av[i])>159||strpbrk(av[i],"\r\n"))return 2;
    port=strchr(av[2],':');
    if(port){
        service=strtoul(port+1,&end,10);
        if(!service||service>65535UL||*end)return 2;
    }
    if(ac==7){
        loginName=av[5];password=av[6];
        if(strlen(loginName)+strlen(password)>120||strchr(loginName,':'))return 2;
    }
    if(!selectHop()||!init()||!arpRequest()||!awaitPacket(0))return 1;
    local=49152u+(u16)(metrics->launches+metrics->x80)%8192;
    if(!strcmp(av[4],"/dev/null"))dest=32769u;
    else{
        if(vol->find(av[4])){puts80("FILE EXISTS");return 1;}
        dest=vol->create(av[4],0);
    }
    if(!dest)return 1;
    strcpy(LINE,"GET /");
    if(strcmp(av[3],"/"))sendtext(av[3]);
    sendtext(" HTTP/1.0\r\nHost: ");sendtext(av[2]);
    sendtext("\r\nConnection: close\r\n");
    basic();sendtext("\r\n");
    ok=dial((u16)service)&&sendData((u8*)LINE,strlen(LINE))&&download(1);
    if(ack)segment(17,0,0);
    if(!ok&&dest!=32769u)vol->unlink(av[4],0);
    puts80(ok?"SESSION OK":"SESSION ERROR");
    return !ok;
}
