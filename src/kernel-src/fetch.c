/* Shared FTP and HTTP client, loaded only while running. */
#pragma code-name ("FETCH")
#pragma rodata-name ("FETCHR")
#include "client.inc"
static u8 filename(const char *s) {
    u8 n=0;
    if(!*s||*s=='.')return 0;
    while(*s) {
        if(*s<'!'||*s>'~'||*s=='/'||*s==92||++n>14)return 0;
        s++;
    }
    return 1;
}
static u8 ftpcode(char digit) {
    char code[4];
    if(!netline()||RX[0]!=digit||strlen(RX)<4)return 0;
    if(RX[3]=='-') {
        memcpy(code,RX,3);code[3]=' ';
        do { if(!netline())return 0; } while(strncmp(code,RX,4));
    }
    return 1;
}
static u8 transmit(u16 ino) {
    u16 n;
    u32 pos=0,len=fs->size(ino);
    while(pos<len) {
        n=fs->read(ino,pos,BUF,512);
        if(!n||!sendbuf(DATA,BUF,n))return 0;
        pos+=n;
    }
    return 1;
}
/* A header read may have already consumed the first bytes of the body.
 * Return failure on timeout even when the expected byte count is unknown. */
#define UNKNOWN 0xffffffffUL
static u8 receiveFile(u16 socket,u16 ino,u32 expected) {
    u16 t=POLLS,n;
    u32 pos=0;
    for(;;) {
        if(socket==CTRL&&avail>off) {
            n=avail-off;
            memcpy(BUF,CHUNK+off,n);
            off=avail;
        } else n=recvbuf(socket,BUF,512);
        if(n) {
            if(pos+n>expected||fs->write(ino,pos,BUF,n)!=n)return 0;
            pos+=n;
            t=POLLS;
        } else {
            if(rd(socket+3)==0x1c) {
                if(stable(socket+38))continue;
                return expected==UNKNOWN||pos==expected;
            }
            if(!rd(socket+3)||!--t)return 0;
        }
    }
}

/* The command line stays in the monitor while DNS reuses PACKET. */
#define loginName (*(char**)0xb610u)
#define password (*(char**)0xb612u)

/* HTTP Basic uses base64, not encryption. Never follow redirects. */
static u8 basic(void) {
    const char *alphabet="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    char *p=TX;
    u8 a,b,c;
    char *q=RX;
    if(!loginName)return 1;
    strcpy(RX,loginName);strcat(RX,":");strcat(RX,password);
    while(*q) {
        a=*q++;
        b=*q;
        c=b?q[1]:0;
        *p++=alphabet[a>>2];
        *p++=alphabet[((a&3)<<4)|(b>>4)];
        *p++=b?alphabet[((b&15)<<2)|(c>>6)]:'=';
        *p++=c?alphabet[c&63]:'=';
        if(b)q++;
        if(c)q++;
    }
    strcpy(p,"\r\n");
    return sendtext("Authorization: Basic ")&&sendtext(TX);
}

/* Ask for a plain identity representation. Never store chunk framing. */
static u8 http(char *host,char *path,u16 ino) {
    u32 length=UNKNOWN;
    char *p;
    if(!sendtext("GET /")||(*path&&!sendtext(path))||
       !sendtext(" HTTP/1.0\r\nHost: ")||!sendtext(host)||
       !sendtext("\r\nConnection: close\r\n")||!basic()||!sendtext("\r\n"))return 0;
    if(!netline()||strncmp(RX,"HTTP/1.",7)||strncmp(RX+8," 200 ",5))return 0;
    while(netline()) {
        if(!*RX)return receiveFile(CTRL,ino,length);
        for(p=RX;*p&&*p!=':';p++)if(*p>='A'&&*p<='Z')*p+=32;
        if(!strncmp(RX,"transfer-encoding:",18))return 0;
        if(!strncmp(RX,"content-length:",15)) {
            p=RX+15;
            while(*p==' ')*p++;
            if(!*p||length!=UNKNOWN)return 0;
            length=0;
            while(*p) {
                if(*p<'0'||*p>'9'||length>3355443UL)return 0;
                length=length*10+(*p++-'0');
            }
        }
    }
    return 0;
}

static u8 ftp(char *path,u16 ino,u8 put) {
    u16 port;
    u8 ok;
    if(!ftpcode('2')||!sendtext("USER ")||!sendtext(loginName?loginName:"anonymous")||!sendtext("\r\n")||!netline())return 0;
    if(*RX=='3') {
        if(!sendtext("PASS ")||!sendtext(password?password:"apple@local")||!sendtext("\r\n")||!ftpcode('2'))return 0;
    } else if(*RX!='2')return 0;
    if(!sendtext("TYPE I\r\n")||!ftpcode('2')||
       !sendtext("EPSV\r\n")||!ftpcode('2'))return 0;
    cursor=strstr(RX,"(|||");
    if(!cursor)return 0;
    cursor+=4;
    if(!decimal(65535u,&port)||!port||*cursor!='|'||!connectto(DATA,port))return 0;
    strcpy(TX,put?"STOR ":"RETR ");
    strcat(TX,path);strcat(TX,"\r\n");
    if(!sendtext(TX)||!ftpcode('1'))return 0;
    ok=put?transmit(ino):receiveFile(DATA,ino,UNKNOWN);
    op(DATA,8);op(DATA,16);
    return ok&&ftpcode('2');
}

/* ftp host get|put file, wget [-O local] http://host[:port]/path */
void fetchcmd(char *cmd,char *arg) {
    char *path,*host,*portText,*local=0,*p;
    u16 port=21,ino=0;
    u8 web=0,put=0,ok=0;
    failed=1;
    loginName=password=0;
    for(p=arg;*p;p++)if(*p<' '||*p>'~')goto syntax;
    while(*arg=='-') {
        p=arg;
        if(!strncmp(p,"-O ",3))local=p+=3;
        else if(!strncmp(p,"--user",6)&&(p[6]=='='||p[6]==' '))loginName=p+=7;
        else if(!strncmp(p,"--password",10)&&(p[10]=='='||p[10]==' '))password=p+=11;
        else goto syntax;
        arg=strchr(p,' ');
        if(!arg||arg==p)goto syntax;
        *arg++=0;
    }
    if(loginName||password) {
        if(!loginName||!password||strchr(loginName,':')||
           strlen(loginName)+strlen(password)>120)goto syntax;
    }
    if(!strncmp(arg,"http://",7)||!strncmp(arg,"ftp://",6)) {
        web=*arg=='h';
        if(web)port=80;
        host=arg+(web?7:6);
        path=strchr(host,'/');
        if(!path||strchr(host,' '))goto syntax;
        *path++=0;
        if(!local) {
            local=path;
            for(p=path;*p;p++)if(*p=='/')local=p+1;
            if(!*local&&web)local="index.html";
        }
    } else {
        host=arg;path=strchr(host,' ');
        if(!path||local)goto syntax;
        *path++=0;
        if(!strncmp(path,"put ",4))put=1;
        else if(strncmp(path,"get ",4))goto syntax;
        path+=4;local=path;
    }
    if(!filename(local)||!*host||strlen(path)>200||(!web&&!*path))goto syntax;
    portText=strchr(host,':');
    if(portText) {
        *portText=0;cursor=portText+1;
        if(!decimal(65535u,&port)||!port||*cursor)goto syntax;
    }
    if(!slot||!init()){text("W5100 ABSENT\n");return;}
    cursor=host;
    if(!parseip(remoteIP)||*cursor) {
        xid=ephemeral();
        if(!readDNS(nameServer)||!query(host,nameServer,remoteIP)){
            text("DNS ERROR\n");goto done;
        }
        op(CTRL,16);
    }
    if(portText)*portText=':';
    off=avail=0;
    ino=fs->find(local);
    if(put) {
        if(!ino||(fs->mode(ino)&DIR))goto done;
    } else if(ino){text("FILE EXISTS\n");goto done;}
    if(!connectto(CTRL,port))goto done;
    if(!put&&!(ino=fs->create(local,0)))goto done;
    ok=web?http(host,path,ino):ftp(path,ino,put);
    if(!ok&&!put)fs->unlink(local,0);
done:
    op(DATA,16);op(CTRL,16);
    failed=!ok;text(ok?"SESSION OK\n":"SESSION ERROR\n");
    return;
syntax:
    text("ftp host get|put file / wget [-O file] [--user U --password P] URL\n");
}
