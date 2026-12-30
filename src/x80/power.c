#include "lib.h"
/* Le cache V7 est en ecriture synchrone. Relire le superbloc sans
 * repasser par ce cache. Un ecart ne doit jamais provoquer sa reecriture. */
static u8 check[512];
static u8 syncVolume(void){
    if(*os->drive||!os->block(1,1,check)||
       memcmp(check,os->monitor->super,512))return 0;
    /* Le chargeur Lua annonce sa presence par BSD6. La commande 3
     * demande aussi le vidage du flux hote, sans modifier de bloc. */
    if(!memcmp((void*)0x8a0,"BSD6",4)){
        REG(0x42)=3;REG(0x43)=0x70;
        REG(0x2fe)=255;REG(0x2ff)=0xb6;
        if(REG(0x2fe))return 0;
    }
    return 1;
}
#ifdef REBOOT
extern void coldStart(void);
#endif
int program(int argc,char **argv){
    (void)argv;
    if(argc!=1)return 2;
#ifdef REBOOT
    if(*os->capture||*os->destination||*os->input){
        puts80("reboot: no redirection");return 1;
    }
#endif
    if(!syncVolume()){puts80("sync: volume check failed");return 1;}
#ifdef REBOOT
    puts80("Rebooting Apple //e");os->refresh();
    coldStart();
#endif
    return 0;
}
