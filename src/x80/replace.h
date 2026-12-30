/* Sur V7, garder un lien vers l'ancienne version jusqu'à l'installation
 * du nouveau fichier. Opération non atomique en cas de panne électrique. */
static u8 publish(char *tmp,char *dest,char *backup){
    if(vol->find(backup)||!os->link(dest,backup))return 0;
    if(!vol->unlink(dest,0)){
        vol->unlink(backup,0);
        return 0;
    }
    if(!os->link(tmp,dest)){
        if(os->link(backup,dest))vol->unlink(backup,0);
        else{outs("old copy: ");puts80(backup);}
        return 0;
    }
    return vol->unlink(backup,0)&&vol->unlink(tmp,0);
}

/* V7 cannot link a file from /tmp into a persistent directory.
 * Prepare both staging names beside the destination instead. */
static char newPath[80],oldPath[80];
static u8 siblingPaths(char *dest,char *stem){
    char *slash=strrchr(dest,'/');
    u16 prefix=slash?slash-dest+1:0;
    if(prefix+strlen(stem)+5>sizeof(newPath))return 0;
    memcpy(newPath,dest,prefix);
    strcpy(newPath+prefix,stem);
    strcpy(oldPath,newPath);
    strcat(newPath,"-new");
    strcat(oldPath,"-old");
    return strcmp(newPath,dest)&&strcmp(oldPath,dest);
}
