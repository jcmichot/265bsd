/* The kernel dispatches ls and cat under /net to the disk client.
 * Save the handle only after mountd returns a complete response. The
 * original nfs.o layout is shared with the hardware client. */
static int legacy(int ac,char **av){
    u8 *mounted=os->nfsMounted;
    u8 listing=!strcmp(av[1],"@ls"),ok;
    u32 service;
    char *end;
    local=900;
    if(ac==4&&strcmp(av[1],"get")){
        service=strtoul(av[2],&end,10);
        if(*end||!service||service>65535UL||av[3][0]!='/'||
           strlen(av[3])>120||!parse(av[1],host))return 2;
        memcpy(n3Host,host,4);
        if(!selectHop()||!init()||!arpRequest()||!awaitPacket(0))return 1;
        n3Begin(0);n3Opaque(av[3],strlen(av[3]));
        if(!n3RPC((u16)service,1536)||!n3Handle(n3Root))return 1;
        memcpy(mounted-70,host,4);memcpy(mounted-66,n3Root,65);
        *mounted=1;puts80("NFS /net RO");return 0;
    }
    if(!*mounted||ac<3||strncmp(av[2],"/net",4)||(av[2][4]&&av[2][4]!='/'))return 1;
    memcpy(host,mounted-70,4);memcpy(n3Host,host,4);
    memcpy(n3Root,mounted-66,65);
    if(!selectHop()||!init()||!arpRequest()||!awaitPacket(0))return 1;
    if(listing||!strcmp(av[1],"@cat")){
        dest=0;
        ok=listing?remoteList(av[2]+4):remoteRead(av[2]+4);
        if(listing)putchar(10);
        return !ok;
    }
    if(ac!=4||strcmp(av[1],"get")||vol->find(av[3]))return 2;
    dest=vol->create(av[3],0);
    if(!dest)return 1;
    if(!remoteRead(av[2]+4)){vol->unlink(av[3],0);return 1;}
    puts80("NFS GET OK");return 0;
}
