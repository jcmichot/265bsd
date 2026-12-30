/* Resolve only the host operand. Credentials and remote pathnames must
 * never be submitted to the resolver as host names. */
static int ftpArgs(int ac,char **av){
    int i,host=1;
    u8 dns;
    while(host<ac&&av[host][0]=='-'){
        if(!strcmp(av[host],"--port")||!strcmp(av[host],"--user")||!strcmp(av[host],"--password"))host++;
        host++;
    }
    dns=host<ac&&named(av[host]);
    strcpy(nextArgs,dns?"ftpaddr ":"");
    for(i=1;i<ac;i++){
        if(strlen(nextArgs)+strlen(av[i])+2>sizeof nextArgs)return 2;
        if(i>1)strcat(nextArgs," ");
        strcat(nextArgs,av[i]);
    }
    return chainFiles(dns?"/lib/csinet":"/lib/csftp");
}

static int fetch(int ac,char **av){
    int i;
    char *dest=0,*user=0,*pass=0,*url=av[ac-1],*path,*host;
    u8 isftp=!strncmp(url,"ftp://",6);
    char *args[12],*port;
    u16 bytes;
    for(i=1;i<ac-1;i++){
        if(!strncmp(av[i],"--user=",7)){user=av[i]+7;continue;}
        if(!strncmp(av[i],"--password=",11)){pass=av[i]+11;continue;}
        if(i+1>=ac-1)return 2;
        if(!strcmp(av[i],"-O"))dest=av[++i];
        else if(!strcmp(av[i],"--user"))user=av[++i];
        else if(!strcmp(av[i],"--password"))pass=av[++i];
        else return 2;
    }
    if(!isftp&&strncmp(url,"http://",7))return 2;
    host=url+(isftp?6:7);
    path=strchr(host,'/');
    if(!path||path==host)return 2;
    if(!dest)dest=strrchr(path,'/')+1;
    if(!*dest)dest="index.html";
    *path++=0;
    if((user&&!pass)||(!user&&pass))return 2;
    if(user&&(!*user||!*pass||strchr(user,':')||strlen(user)+strlen(pass)>120))return 2;
    if(!isftp){
        bytes=2*strlen(host)+strlen(path)+strlen(dest)+16;
        if(user)bytes+=strlen(user)+strlen(pass)+2;
        if(bytes>=sizeof nextArgs)return 2;
        port=strchr(host,':');
        if(port)*port=0;
        i=named(host);
        strcpy(nextArgs,i?"webaddr ":"");
        strcat(nextArgs,host);
        if(port)*port=':';
        strcat(nextArgs," ");strcat(nextArgs,host);
        strcat(nextArgs," ");strcat(nextArgs,*path?path:"/");
        strcat(nextArgs," ");strcat(nextArgs,dest);
        if(user){
            strcat(nextArgs," ");strcat(nextArgs,user);
            strcat(nextArgs," ");strcat(nextArgs,pass);
        }
        return chainFiles(i?"/lib/csinet":"/lib/csweb");
    }
    if(!*path)return 2;
    i=1;
    port=strchr(host,':');
    if(port){
        *port++=0;
        if(!*port)return 2;
        args[i++]="--port";args[i++]=port;
    }
    if(user){args[i++]="--user";args[i++]=user;}
    if(pass){args[i++]="--password";args[i++]=pass;}
    args[i++]=host;args[i++]="get";args[i++]=path;args[i++]=dest;
    return ftpArgs(i,args);
}
