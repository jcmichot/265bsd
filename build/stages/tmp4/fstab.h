/* Keep administrator policy separate from the last successful mounts.
 * Each record is a single line. Names containing spaces are not accepted. */
#define LAST_MOUNT "/etc/mtab"
#if defined(CMD_mount) || defined(CMD_umount) || defined(PRODOS_TABLE)
static void remember(char *dev,char *point,char *type,char *mode){
    char *records=(char*)0xb800,*line=records,*next,*p;
    u16 ino,n;
    if(MREPLAY)return;
    ino=vol->find(LAST_MOUNT);
    n=ino?vol->size(ino):0;
    if(ino&&(vol->size(ino)>1536||vol->read(ino,0,records,n)!=n))goto bad;
    records[n]=0;
    while(*line){
        next=strchr(line,10);
        if(!next)goto bad;
        p=strchr(line,' ');
        if(p&&p<next&&!strncmp(p+1,point,strlen(point))&&p[1+strlen(point)]==' '){
            memmove(line,next+1,strlen(next+1)+1);
        }else line=next+1;
    }
    if(dev){
        if(strlen(dev)>14||strlen(point)>45||strlen(records)>1450)goto bad;
        strcat(records,!strcmp(dev,"hd2")?"/dev/hd2":dev);
        strcat(records," ");strcat(records,point);strcat(records," ");
        strcat(records,type);strcat(records," ");strcat(records,mode);
        strcat(records," 0 0\n");
    }
    if(!*records){
        if(!ino||vol->unlink(LAST_MOUNT,0))return;
    }else if(os->save(LAST_MOUNT,records,strlen(records),0))return;
bad:
    puts80("mount: cannot update /etc/mtab");
}
#if defined(CMD_mount) || defined(PRODOS_TABLE)
static void resumeMount(void){
    if(MREPLAY){
        strcpy((char*)0x7100,"-a");
        os->arguments=(char*)0x7100;
        os->command="/bin/mount";
        os->monitor->m->refresh=7;
    }
}
#endif
#endif
#if defined(CMD_mount) || defined(CMD_df)
static void poolInfo(void){
    u16 pages=*os->poolSize,used=*os->poolUsed;
    if(route(127)<MCOUNT){outs("AUX /ram: ");dec80(used,1);putchar(47);dec80(pages,1);puts80(" pages");return;}
    outs("AUX /ram + /tmp: ");dec80(used,1);putchar('/');
    dec80(pages,1);puts80(" pages (512 B), /tmp overflow on V7");
}
#endif
#ifdef CMD_mount
static u16 poolMap[256];
static u8 atBoot;
/* A shared limit can only shrink before the first allocation. Otherwise
 * the modulo used by the hash table would change under open files. */
static void configurePool(char *options){
    char *s=strstr(options,"size=");
    u32 bytes;
    if(!atBoot||!s||*os->poolUsed)return;
    s+=5;
    if(!strcmp(s,"auto"))return;
    bytes=strtoul(s,&s,10);
    if(bytes>1048576UL)return;
    if(*s=='k'||*s=='K'){if(bytes>1024)return;bytes*=1024; s++;}
    else if(*s=='m'||*s=='M'){if(bytes!=1)return;bytes=1048576UL;s++;}
    if((*s&&*s!=',')||bytes<512){puts80("tmpfs: invalid size");return;}
    bytes>>=9;
    if(bytes<*os->poolSize)*os->poolSize=bytes;
}
#define table ((char*)0xb800)
static char request[96],pathName[80];
/* Purge only descendants of the two known temporary roots, before any
 * secondary filesystem has been mounted. Never interpret a damaged name. */
static u8 purge(u16 dir,u8 depth){
    char entry[17];
    u16 pos,child;
    u8 base=strlen(pathName),isdir;
    u32 size=vol->size(dir);
    if(depth>10||base>63||size>65520)return 0;
    for(pos=32;pos<size;pos+=16){
        if(vol->read(dir,pos,entry,16)!=16)return 0;
        child=*(u16*)entry;
        if(!child)continue;
        entry[16]=0;
        if(child<=19||child>8192||!entry[2]||strchr(entry+2,'/')||
           !strcmp(entry+2,".")||!strcmp(entry+2,".."))return 0;
        strcat(pathName,"/");strcat(pathName,entry+2);
        if(vol->find(pathName)!=child)return 0;
        isdir=(vol->mode(child)&DIR)!=0;
        if(isdir&&!purge(child,depth+1))return 0;
        if(!vol->unlink(pathName,isdir))return 0;
        pathName[base]=0;
    }
    return 1;
}
static char *token(char **cursor){
    char *start;
    while(**cursor==' '||**cursor=='\t')++*cursor;
    start=*cursor;
    while(**cursor&&**cursor!=' '&&**cursor!='\t'&&**cursor!='\r')++*cursor;
    if(**cursor)*(*cursor)++=0;
    return start;
}
/* 0: no policy, 1: selected, 2: disabled or invalid. */
static u8 fromTable(char *name){
    u16 ino=vol->find(name),n;
    u8 index=0,policy=0;
    char *line,*next,*dev,*point,*type,*mode;
    if(!ino)return 0;
    if(vol->size(ino)>1536)return 2;
    n=vol->read(ino,0,table,1536);
    if(n!=vol->size(ino))return 2;
    table[n]=0;
    for(line=table;line;line=next){
        next=strchr(line,'\n');if(next)*next++=0;
        dev=token(&line);
        if(!*dev||*dev=='#')continue;
        point=token(&line);type=token(&line);mode=token(&line);
        if(!strcmp(type,"tmpfs")&&!strcmp(point,"/tmp")){
            if(REG(0x886)<=*os->banks)configurePool(mode);continue;
        }
        if(!strcmp(point,"/")||!strcmp(type,"ramfs"))continue;
        policy=2;
        if(++index<=MREPLAY)continue;
        if(strncmp(dev,"/dev/",5)||strlen(dev)>14||*point!='/'||strlen(point)>45)return 2;
        if(strstr(mode,"noauto"))continue;
        if(route(selector(vol->find(dev)))<MCOUNT)continue;
        if(strcmp(mode,"ro")&&strcmp(mode,"rw")&&strcmp(mode,"defaults"))return 2;
        if(!strcmp(type,"prodos"))strcpy(request,!strcmp(mode,"rw")?"prodos rw ":"prodos ");
        else if(!strcmp(type,"dos33"))strcpy(request,!strcmp(mode,"rw")?"dos33 -o rw ":"dos33 ");
        else if(!strcmp(type,"v7"))strcpy(request,!strcmp(mode,"rw")?"v7 -o rw ":"v7 ");
        else return 2;
        strcat(request,dev);strcat(request," ");strcat(request,point);
        MREPLAY=index;
        return 1;
    }
    return policy;
}
static u8 restore(void){
    u8 status;
    os->aux(1,0,0x60,poolMap);
    if(poolMap[0]){
        atBoot=1;
        poolMap[0]=0;
        os->aux(2,0,0x60,poolMap);
        if(!*os->secondEnd){
            strcpy(pathName,"/ram");
            if(vol->find(pathName)!=19||!purge(19,0))puts80("ramfs: cleanup incomplete");
            strcpy(pathName,"/tmp");
            if(vol->find(pathName)!=12||!purge(12,0))puts80("tmpfs: cleanup incomplete");
            /* The boot script starts RAM V7 after cleanup. */
        }
    }

    status=fromTable("/etc/fstab");
    if(!status)status=fromTable(LAST_MOUNT);
    if(status==1){outs("mount: ");puts80(request);}
    else {MREPLAY=0;if(status==2&&atBoot)puts80("mount: skipped (noauto or invalid entry)");}
    return status==1;
}
#endif
