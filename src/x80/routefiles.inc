/* Keep the path arguments in resident memory across overlay transitions. */
static int chainFiles(char *module){
    strcpy(os->consoleLine,nextArgs);
    os->arguments=os->consoleLine;
    os->command=module;
    metrics->refresh=7;
    return 0;
}
static int files(char *name,int ac,char **av){
    u8 smb=!strcmp(name,"smb"),probe=!strcmp(name,"smbprobe");
    char *server,*share,*path;
    int i,first=probe?1:2;
    u16 bytes=16;
    for(i=1;i<ac;i++){
        bytes+=strlen(av[i])+1;
        if(bytes>=sizeof nextArgs)return 2;
    }
    if(!strcmp(name,"nfs")&&ac==2&&!strcmp(av[1],"umount")){
        *os->nfsMounted=0;
        puts80("NFS OFF");return 0;
    }
    if(!strcmp(name,"nfs")&&(ac==3||(ac==4&&strcmp(av[1],"ls")))){
        nextArgs[0]=0;
        for(i=1;i<ac;i++){
            if(i>1)strcat(nextArgs," ");
            strcat(nextArgs,av[i]);
        }
        return chainFiles("/bin/csnfs");
    }
    if(!strcmp(name,"netindex")||!strcmp(name,"nfsmount")||!strcmp(name,"smbmount")){
        nextArgs[0]=0;
        for(i=1;i<ac;i++){
            if(i>1)strcat(nextArgs," ");
            strcat(nextArgs,av[i]);
        }
        return chainFiles(*name=='s'?"/bin/cssmbmnt":name[1]=='f'?"/bin/csnfsmnt":"/bin/csindex");
    }
    if(ac<first+2)return 2;
    server=av[first];share=av[first+1];
    if(!probe&&!strcmp(av[1],"get")&&ac==6)
        return forward(smb?"/bin/cssmb":"/bin/csnfs",server,share,av[4],av[5],159);
    if(!probe&&!strcmp(av[1],"cat")&&ac==5)
        return forward(smb?"/bin/cssmb":"/bin/csnfs",server,share,av[4],"/dev/tty",159);
    if(probe?ac!=3:(strcmp(av[1],"ls")||ac>5))return 2;
    path=probe?"/":ac==5?av[4]:"";
    strcpy(nextArgs,"-L ");
    if(smb||probe)strcat(nextArgs,"//");
    strcat(nextArgs,server);
    strcat(nextArgs,smb||probe?"/":":");
    strcat(nextArgs,share);
    if(*path){strcat(nextArgs," ");strcat(nextArgs,path);}
    return chainFiles(smb||probe?"/bin/cssmbmnt":"/bin/csnfsmnt");
}
