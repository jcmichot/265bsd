/* Shared by the console editor and su. Each binding has 48 bytes.
 * Names are at most 11 bytes, homes at most 19 and groups at most
 * five five-digit numbers. These strings never authorize access. */
static const char homeKey[]="HOME=",logKey[]="LOGNAME=",userKey[]="USER=";
static const char uidKey[]="UID=",gidKey[]="GID=",groupsKey[]="GROUPS=";
static const char effectiveKey[]="E";
static void identityVars(char *base,u8 *flags,Identity *who)
{
    char (*v)[48]=(char (*)[48])base;
    char *g=v[14];
    u8 i;
    strcpy(v[3],homeKey);strcat(v[3],who->home);
    strcpy(v[4],logKey);strcat(v[4],who->name);
    strcpy(v[5],userKey);strcat(v[5],who->name);
    strcpy(v[10],uidKey);utoa(who->uid,v[10]+4,10);
    strcpy(v[11],gidKey);utoa(who->gid,v[11]+4,10);
    strcpy(v[12],effectiveKey);strcat(v[12],v[10]);
    strcpy(v[13],effectiveKey);strcat(v[13],v[11]);
    strcpy(g,groupsKey);strcat(g,v[11]+4);
    for(i=0;i<4 && who->extra[i]!=65535u;i++){
        g+=strlen(g);
        *g++=' ';
        utoa(who->extra[i],g,10);
    }
    memset(flags+10,1,5);
}
