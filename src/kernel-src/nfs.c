/* Client NFSv3/UDP de lecture. XDR borné, sans récursion ni portmapper.
 * Le serveur mountd et son port sont explicitement fournis au montage.
 * Identité AUTH_SYS non privilégiée, uid/gid 65534. */
#pragma code-name ("NFS")
#pragma rodata-name ("NFSR")
#define NFS_ONLY
#include "socket.h"
#define X ((u8*)0xb010u)
#define HANDLE ((u8*)0xb700u)
#define COOKIE ((u8*)0xba00u)
static u8 host[4],root[65],error;
u8 mountedNFS;
#define mounted mountedNFS
static u16 xid=100,offset,limit;
static void put(u16 v) {
    if(offset>1396) {error=1;return;}
    X[offset++]=0;X[offset++]=0;X[offset++]=v>>8;X[offset++]=v;
}
static void opaque(const void *src,u16 n) {
    put(n);
    if(n>512||offset+n>1396) {error=1;return;}
    memcpy(X+offset,src,n);offset+=n;
    while(offset&3) X[offset++]=0;
}
static u8 *take(u16 n) {
    u8 *p=X+offset;
    if(error||offset>limit||n>limit-offset) {error=1;return X;}
    offset+=n;return p;
}
static u16 get(void) {
    u8 *p=take(4);
    if(error||p[0]||p[1]) {error=1;return 0;}
    return ((u16)p[2]<<8)|p[3];
}
static u16 blob(u8 *out,u16 max) {
    u16 n=get();
    u8 *p;
    if(n>max) {error=1;return 0;}
    p=take((n+3)&~3u);
    if(!error)memcpy(out,p,n);
    return n;
}
static void begin(u8 procedure) {
    offset=error=0;
    put(++xid);put(0);put(2);
    put(procedure==1?0x86a5u:0x86a3u); /* mot bas de 100005 ou 100003 */
    X[13]=1; /* numéro de programme sur 32 bits */
    put(3);put(procedure);
    put(1);put(28);put(xid);opaque("apple2",6);
    put(65534u);put(65534u);put(0);put(0);put(0);
}
static u8 rpc(u16 port) {
    u16 n,t=POLLS;
    if(error)return 0;
    target(CTRL,host,port);
    if(!sendbuf(CTRL,X,offset))return 0;
    while(--t&&!stable(CTRL+38)) {}
    if(!t||recvbuf(CTRL,PACKET,8)!=8||memcmp(PACKET,host,4)||
       (((u16)PACKET[4]<<8)|PACKET[5])!=port)return 0;
    limit=((u16)PACKET[6]<<8)|PACKET[7];offset=0;
    if(limit>1500||limit<28||recvbuf(CTRL,X,limit)!=limit)return 0;
    if(get()!=xid||get()!=1||get()!=0)return 0;
    get();n=get();if(n>400)return 0;
    take((n+3)&~3u);
    return get()==0 && get()==0 && !error;
}
static u8 handle(u8 *p) {
    *p=blob(p+1,64);
    return !error && *p!=0;
}
static void postattr(void) {if(get())take(84);}
static u8 resolve(char *path) {
    char *start;
    memcpy(HANDLE,root,65);
    while(*path) {
        while(*path=='/')path++;
        if(!*path)break;
        start=path;while(*path && *path!='/')path++;
        if(path-start==2 && !strncmp(start,"..",2))return 0;
        begin(3);opaque(HANDLE+1,*HANDLE);opaque(start,path-start);
        if(!rpc(2049)||!handle(HANDLE))return 0;
    }
    return 1;
}
static u8 readdir3(void) {
    u8 pages=64;
    u16 n,i;
    memset(COOKIE,0,16);
    while(pages--) {
        begin(16);opaque(HANDLE+1,*HANDLE);
        memcpy(X+offset,COOKIE,16);offset+=16;put(1024);
        if(!rpc(2049))return 0;
        postattr();memcpy(COOKIE+8,take(8),8);
        while(get()&&!error) {
            take(8);n=blob(HANDLE+80,255);
            memcpy(COOKIE,take(8),8);
            if(error)return 0;
            for(i=0;i<n;i++)emit(HANDLE[80+i]>=32?HANDLE[80+i]:'?');
            emit(' ');
        }
        if(get()&&!error) {emit(10);return 1;}
        if(error)return 0;
    }
    return 0;
}
/* NFS offset is a 64-bit XDR integer. V7 uses its low 32 bits. */
static u8 read3(u16 ino) {
    u32 pos=0;
    u16 n,eof,i;
    for(;;) {
        begin(6);opaque(HANDLE+1,*HANDLE);
        put(0);put((u16)pos);
        X[offset-4]=(u8)(pos>>24);
        X[offset-3]=(u8)(pos>>16);
        put(512);
        if(!rpc(2049))return 0;
        postattr();n=get();eof=get();
        if(n>512||pos>0xffffffffUL-n||blob(HANDLE+80,512)!=n||error)return 0;
        if(ino) {
            if(n && fs->write(ino,pos,HANDLE+80,n)!=n)return 0;
        } else for(i=0;i<n;i++)emit(HANDLE[80+i]);
        if(eof)return 1;
        if(!n)return 0;
        pos+=n;
    }
    return 0;
}
/* A failed read must never replace a local file. */
static u8 copyLocal(char *path) {
    char *local=strchr(path,' '),*leaf;
    u16 ino;
    if(!mounted||!local||strncmp(path,"/net/",5))return 0;
    *local++=0;
    leaf=strrchr(local,'/');
    leaf=leaf?leaf+1:local;
    if(!*leaf||strlen(leaf)>14||strchr(local,' ')||fs->find(local))return 0;
    if(!resolve(path+4))return 0;
    ino=fs->create(local,0);
    if(!ino)return 0;
    if(!read3(ino)){fs->unlink(local,0);return 0;}
    text("NFS GET OK\n");
    return 1;
}
void nfscmd(char *cmd,char *arg) {
    u16 port;
    u8 ok=0;
    if(!strcmp(cmd,"nfs")&&!strcmp(arg,"umount")) {mounted=0;text("NFS OFF\n");return;}
    if(!init()||!openport(CTRL,900,2)) {failed=1;text("NFS OFFLINE\n");return;}
    if(!strcmp(cmd,"nfs")) {
        if(!strncmp(arg,"get ",4)){ok=copyLocal(arg+4);goto finish;}
        mounted=0;
        cursor=arg;
        if(!parseip(host)||*cursor++!=' '||!decimal(65535u,&port)||!port||
           *cursor++!=' '||*cursor!='/')goto finish;
        begin(1);opaque(cursor,strlen(cursor));
        if(rpc(port)&&handle(root)) {
            text("NFS /net RO\n");mounted=ok=1;
        }
    } else if(mounted && resolve(arg+4)) {
        ok=!strcmp(cmd,"ls")?readdir3():read3(0);
    }
finish:
    op(CTRL,16);
    if(!ok) {failed=1;text("NFS ERROR\n");}
}
