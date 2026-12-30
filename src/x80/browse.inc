/* Reuse the mount client's authentication and directory walker without
 * allocating an index or changing the mount table. */
static int browse(char *arg){
    char *relative=strchr(arg,' ');
    u8 ok;
    if(relative)*relative++=0;
    else relative="";
#ifndef SMB
    if(!nfsSpec(arg))return 1;
    arg=INFO->spec;
#endif
    browsing=1;
    ok=remoteStart(arg);
    if(ok){
#ifdef SMB
        if(!strcmp(relative,"/"))puts80(guest==1?"GUEST":"NULL");
        else
#endif
        ok=remoteList(relative);
    }
    remoteStop();
    if(!ok)puts80("Remote directory unavailable");
    return !ok;
}
