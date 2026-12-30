/* Only the tmpfs /tmp row is relevant. The kernel already reserved the
 * physical banks. size= controls the formatted volume, not that reservation. */
static char policy[1537];
static char *field4(char **cursor){
    char *start;
    while(**cursor==' '||**cursor=='\t')++*cursor;
    start=*cursor;
    while(**cursor && **cursor!=' ' && **cursor!='\t' && **cursor!='\r')++*cursor;
    if(**cursor)*(*cursor)++=0;
    return start;
}
static u16 requested(u16 capacity){
    char *line,*next,*point,*type,*option,*end;
    u16 ino=vol->find("/etc/fstab"),n;
    u32 value;
    if(!ino)return capacity;
    if(vol->size(ino)>1536)goto invalid;
    n=vol->read(ino,0,policy,1536);
    if(n!=vol->size(ino))goto invalid;
    policy[n]=0;
    for(line=policy;line;line=next){
        next=strchr(line,10);
        if(next)*next++=0;
        option=field4(&line);
        if(!*option||*option=='#')continue;
        point=field4(&line);type=field4(&line);
        if(strcmp(point,"/tmp")||strcmp(type,"tmpfs"))continue;
        option=field4(&line);
        while(*option){
            end=strchr(option,',');
            if(end)*end++=0;
            if(!strncmp(option,"size=",5)){
                option+=5;
                if(!strcmp(option,"auto"))return capacity;
                if(*option<'0'||*option>'9')goto invalid;
                value=strtoul(option,&end,10);
                if(*end=='k'||*end=='K'){if(value>2048)goto invalid;value*=1024;end++;}
                else if(*end=='m'||*end=='M'){if(value>1)goto invalid;value*=1048576UL;end++;}
                if(*end||value<32768UL||value>capacity*512UL||(value&511))goto invalid;
                return (u16)(value>>9);
            }
            if(!end)break;
            option=end;
        }
    }
    return capacity;
invalid:
    puts80("tmpfs: invalid size, using auto");
    return capacity;
}
