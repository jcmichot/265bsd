/* Only numeric IPv4 peers on the directly connected /24. No overwrite. */
int program(int argc,char **argv){
    u8 ok;
    if(argc!=5||!*os->cs||!parse(argv[1],host)||memcmp(host,ipaddr,3)||
       !host[3]||host[3]==255||!memcmp(host,ipaddr,4)||strlen(argv[3])>80||
       strlen(argv[2])>80||!init())return 1;
    local=49152u+(u16)(metrics->launches+metrics->x80)%8192;
    if(!arpRequest()||!awaitPacket(0))return 1;
    dest=vol->find(argv[4]);
#ifdef CS_GET
    if(!strcmp(argv[2],"put")){if(!dest)return 1;}
    else
#endif
    {if(dest)return 1;dest=vol->create(argv[4],0);}
    if(!dest)return 1;
    ok=transfer(argv);
#ifndef CS_NFS
    if(ack)segment(17,0,0);
#endif
    if(!ok){if(strcmp(argv[2],"put"))vol->unlink(argv[4],0);puts80("CS ERROR");return 1;}
    puts80("CS OK");
    return 0;
}
