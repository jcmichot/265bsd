/* Prefer the exact V7 name. Otherwise accept a single case-insensitive
 * directory match. Never overwrite an arbitrary member of a collision. */
static u8 matchName(char *leaf){
    char entry[17],found[15];
    u16 dir,at;
    u32 size;
    if(vol->find(path))return 1;
    leaf[-1]=0;
    dir=vol->find(*path?path:"/");
    leaf[-1]='/';
    if(!dir||!(vol->mode(dir)&DIR))return 1;
    size=vol->size(dir);
    if(size>65520UL)return 0;
    found[0]=0;
    for(at=0;at<size;at+=16){
        if(vol->read(dir,at,entry,16)!=16)return 0;
        entry[16]=0;
        if(!*(u16*)entry||stricmp(leaf,entry+2))continue;
        if(*found)return 0;
        strcpy(found,entry+2);
    }
    if(*found)strcpy(leaf,found);
    return 1;
}
static u8 resolve(char *arg){
    char *start,*q;
    if(*arg=='/')strcpy(path,"/");else strcpy(path,prefix);
    while(*arg){
        if(*arg=='/'){arg++;continue;}
        start=arg;
        while(*arg&&*arg!='/')arg++;
        if(*arg)*arg++=0;
        if(!strcmp(start,"."))continue;
        if(!strcmp(start,"..")){
            q=strrchr(path,'/');
            if(q){if(q==path)q++;*q=0;}
            continue;
        }
        if(strlen(start)+strlen(path)+2>96)return 0;
        if(strcmp(path,"/"))strcat(path,"/");
        q=path+strlen(path);
        strcat(path,start);
        if(!matchName(q))return 0;
    }
    return 1;
}
