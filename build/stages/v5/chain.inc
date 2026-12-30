/* The kernel routes A_NET applications to ping on a CS-only machine.
 * Chain to a protocol overlay, using the existing X80 loader contract.
 * Each rewritten argument list must fit inside the original one. */
static char nextArgs[160];
static int forward(char *module,char *ip,char *method,char *src,char *dst,u16 room){
    u16 bytes=strlen(ip)+strlen(method)+strlen(src)+strlen(dst)+3;
    if(bytes>room||bytes>=sizeof nextArgs||!*ip||!*method||!*src||!*dst)return 1;
    strcpy(nextArgs,ip);strcat(nextArgs," ");strcat(nextArgs,method);
    strcat(nextArgs," ");strcat(nextArgs,src);strcat(nextArgs," ");strcat(nextArgs,dst);
    strcpy(os->arguments,nextArgs);
    os->command=module;
    metrics->refresh=7;
    return 0;
}
static int route(char *name,int ac,char **av){
    char *ip,*path,*method;
    u16 room;
    if(ac<2)return 1;
    room=av[ac-1]+strlen(av[ac-1])-av[1];
    if(!strcmp(name,"ftp")&&ac==5){
        if(!strcmp(av[2],"get"))return forward("/bin/csget",av[1],"ftp",av[3],av[4],room);
        if(!strcmp(av[2],"put"))return forward("/bin/csget",av[1],"put",av[4],av[3],room);
    }
    if(!strcmp(name,"wget")&&ac==4&&!strcmp(av[1],"-O")){
        if(!strncmp(av[3],"http://",7)){method="http";ip=av[3]+7;}
        else if(!strncmp(av[3],"ftp://",6)){method="ftp";ip=av[3]+6;}
        else return 1;
        path=strchr(ip,'/');
        if(!path)return 1;
        *path++=0;
        return forward("/bin/csget",ip,method,path,av[2],room);
    }
    if(ac==6&&!strcmp(av[1],"get")){
        if(!strcmp(name,"nfs"))return forward("/bin/csnfs",av[2],av[3],av[4],av[5],room);
        if(!strcmp(name,"smb"))return forward("/bin/cssmb",av[2],av[3],av[4],av[5],room);
    }
    puts80("cs0: unsupported syntax");
    return 1;
}
