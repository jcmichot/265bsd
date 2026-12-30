/* Interactive BSD-style FTP for the W5100. The whole session runs in
 * one X80 overlay. No data or code is allocated in resident kernel RAM. */
#pragma code-name ("FTP")
#pragma rodata-name ("FTPR")
#include "client.inc"

/* Above packet scratch, below the extension at $b800. */
#define connected REG(0xb610)
#define asciiMode REG(0xb611)
#define prompting REG(0xb612)
#define verbose REG(0xb613)
#define activeMode REG(0xb619)
#define resumeMode REG(0xb61a)
#define hashMode REG(0xb614)
#define bellMode REG(0xb615)
#define INPUT ((char*)0xb700u)
#define SAVED ((char*)0xb620u)
#define SECRET ((char*)0xb680u)
#define SHOW(s) do { text(s);emit(10); } while(0)

static void drop(void) {
    op(DATA,16);op(CTRL,16);
    connected=0;
    off=avail=0;
}

/* Return the reply class. The last line stays in RX for EPSV/PASV. */
static u8 replyCode(void) {
    char prefix[4];
    u8 multi=0;
    while(netline()) {
        if(verbose||RX[0]>='4')SHOW(RX);
        if(multi) {
            if(strncmp(prefix,RX,4))continue;
        } else {
            if(strlen(RX)<3)break;
            if(RX[3]=='-') {
                memcpy(prefix,RX,3);prefix[3]=' ';multi=1;
                continue;
            }
        }
        if(!strncmp(RX,"421",3))break;
        return RX[0]-'0';
    }
    drop();text("Connection lost\n");return 0;
}

static u8 request(const char *verb,const char *arg) {
    if(!connected)return 0;
    strcpy(TX,verb);
    if(arg&&*arg){strcat(TX," ");strcat(TX,arg);}
    strcat(TX,"\r\n");
    if(!sendtext(TX)){drop();return 0;}
    return replyCode();
}

/* Never pass passwords to the shell line editor or command history. */
static u8 ask(const char *prompt,char *p,u8 secret) {
    u8 n=0,c;
    text(prompt);flush();
    for(;;) {
        c=key();
        if(c==13||c==10)break;
        if(c==3||c==4){emit(10);return 0;}
        if(c==8||c==127) {
            if(n){n--;if(!secret)text("\b \b");}
        } else if(c>=32&&c<127&&n<119) {
            p[n++]=c;
            if(!secret)emit(c);
        }
        if(!secret)flush();
    }
    p[n]=0;emit(10);return 1;
}

static char *split(char *p) {
    while(*p&&*p!=' ')p++;
    if(*p)*p++=0;
    while(*p==' ')p++;
    return p;
}

static u8 loginFTP(char *user,char *pass) {
    u8 r;
    if(!*user)user="anonymous";
    r=request("USER",user);
    if(r==3) {
        if(!pass) {
            if(!strcmp(user,"anonymous"))pass="apple@local";
            else {
                if(!ask("Password: ",SECRET,1)){memset(SECRET,0,120);return 0;}
                pass=SECRET;
            }
        }
        r=request("PASS",pass);
        memset(SECRET,0,120);memset(TX,0,256);
    }
    if(r!=2)return 0;
    asciiMode=0;
    return request("TYPE","I")==2;
}

static u8 dial(char *host,char *service) {
    u16 port=21;
    if(connected){text("Close first\n");return 0;}
    if(!*host||!slot||serial==3||!init()){text("Check host or W5100\n");return 0;}
    if(*service) {
        cursor=service;
        if(!decimal(65535u,&port)||*cursor||!port)return 0;
    }
    cursor=host;
    if(!parseip(remoteIP)||*cursor) {
        xid=ephemeral();
        if(!readDNS(nameServer)||!query(host,nameServer,remoteIP)){
            op(CTRL,16);text("DNS error\n");return 0;
        }
        op(CTRL,16);
    }
    off=avail=0;
    if(connectto(CTRL,port)) {
        connected=1;
        if(replyCode()==2)return 1;
    }
    drop();text("Open failed\n");return 0;
}

/* Always connect to the control peer, ignoring the address in a PASV
 * response. This also handles servers behind a NAT gateway. */
static u8 passive(void) {
    u16 port,v;
    u8 i;
    if(request("EPSV",0)==2) {
        cursor=strstr(RX,"(|||");
        if(!cursor)return 0;
        cursor+=4;
        if(!decimal(65535u,&port)||*cursor!='|')return 0;
    } else {
        if(request("PASV",0)!=2)return 0;
        cursor=strchr(RX,'(');
        if(!cursor)return 0;
        cursor++;
        for(i=0;i<6;i++) {
            if(!decimal(255,&v))return 0;
            if(i==4)port=v<<8;
            if(i==5)port+=v;
            else if(*cursor++!=',')return 0;
        }
    }
    return port&&connectto(DATA,port);
}

#define GET 1
#define PUT 2
#define APPEND 3
#define LIST 4
#define NAMES 5
#define EXPAND 6
/* Keep a snapshot of names in unused space after NETSTART. A later
 * transfer cannot invalidate it by reusing the packet buffer. */
#define FILES ((char*)0x8140)
#define usedNames (*(u16*)0xb616u)
#define overflow REG(0xb618)

static void addNameByte(u8 c) {
    if(c==13)return;
    if(c==10)c=' ';
    else if(c<=' '||c>126||c=='/'){overflow=1;return;}
    if(usedNames>=958){overflow=1;return;}
    FILES[usedNames++]=c;
}

static u8 copyData(u16 ino,u8 kind) {
    u32 pos=0,len;
    u16 n,i,t=POLLS,m;
    u8 c;
    if(resumeMode)pos=fs->size(ino);
    if(kind==PUT||kind==APPEND) {
        len=fs->size(ino);
        while(pos<len) {
            n=fs->read(ino,pos,BUF,asciiMode?256:512);
            if(!n||n>512)return 0;
            pos+=n;
            if(hashMode)emit(35);
            if(asciiMode) {
                for(i=m=0;i<n;i++) {
                    if(BUF[i]==10)((u8*)RX)[m++]=13;
                    ((u8*)RX)[m++]=BUF[i];
                }
                if(!sendbuf(DATA,RX,m))return 0;
            } else if(!sendbuf(DATA,BUF,n))return 0;
        }
        return 1;
    }
    while(--t) {
        n=recvbuf(DATA,BUF,512);
        if(!n) {
            if(rd(DATA+3)==28&&!stable(DATA+38))return 1;
            continue;
        }
        t=POLLS;
        if(kind==EXPAND) {
            for(i=0;i<n;i++)addNameByte(BUF[i]);
        } else if(kind>=LIST) {
            for(i=0;i<n;i++){
                c=BUF[i];
                if(c==10||c==9||(c>=32&&c<127))emit(c);
            }
            flush();
        } else {
            if(asciiMode) {
                for(i=m=0;i<n;i++)if(BUF[i]!=13)BUF[m++]=BUF[i];
                n=m;
            }
            if(n&&fs->write(ino,pos,BUF,n)!=n)return 0;
            pos+=n;
            if(hashMode)emit(35);
        }
    }
    return 0;
}


/* Active mode accepts a data connection from the control peer only. */
#pragma code-name ("FTPEX")
static u8 advertise(void) {
    u16 port=ephemeral();
    u8 i,v;
    char *p=RX;
    if(!openport(DATA,port,1)||!op(DATA,2))return 0;
    for(i=0;i<6;i++) {
        v=i<4?ip[i]:i==4?port>>8:port;
        if(v>=100)*p++='0'+v/100;
        if(v>=10)*p++='0'+v/10%10;
        *p++='0'+v%10;
        *p++=i==5?0:',';
    }
    return request("PORT",RX)==2;
}
#pragma code-name ("FTP")
static u8 acceptPeer(void) {
    u16 t=POLLS;
    u8 i;
    while(--t&&rd(DATA+3)!=23&&rd(DATA+3)!=28){}
    if(!t)return 0;
    for(i=0;i<4;i++)if(rd(DATA+12+i)!=remoteIP[i])return 0;
    return 1;
}
#pragma code-name ("FTP")
static u8 restart(u16 ino) {
    u32 n=fs->size(ino);
    char *p=RX+16;
    *p=0;
    do {*--p='0'+(u8)(n%10);n/=10;}while(n);
    return request("REST",p)==3;
}

/* Local names are limited to one V7 component. Use lcd for paths. */
static u8 transfer(u8 kind,char *first,char *second) {
    u16 ino=0;
    u8 ok=0;
    char *local=first,*remote=first;
    const char *verb;
    if(kind==GET) {
        if(*second)local=second;
        else {local=strrchr(first,'/');local=local?local+1:first;}
    } else if(*second)remote=second;
    if(kind<LIST) {
        if(!*local||strlen(local)>14||strchr(local,'/'))return 0;
        ino=fs->find(local);
        if(kind==GET&&!resumeMode) {
            if(ino){text("FILE EXISTS\n");return 0;}
            ino=fs->create(local,0);
            if(!ino)return 0;
        } else if(!ino||(fs->mode(ino)&DIR))return 0;
    }
    verb=kind==GET?"RETR":kind==PUT?"STOR":kind==APPEND?"APPE":kind==LIST?"LIST":"NLST";
    if((activeMode?advertise():passive())&&(!resumeMode||restart(ino))&&request(verb,remote)==1) {
        ok=(!activeMode||acceptPeer())&&copyData(ino,kind);
        op(DATA,8);op(DATA,16);
        if(!ok)drop();
        else ok=replyCode()==2;
    } else op(DATA,16);
    if(!ok&&kind==GET&&!resumeMode)fs->unlink(local,0);
    return ok;
}

/* Table indexed by command number. Aliases deliberately share handlers. */
static const char commands[]=
    "quit bye exit help ? open close disconnect user status verbose prompt "
    "ascii binary image type lcd lpwd lls pwd cd cdup mkdir rmdir delete "
    "rename quote site system size modtime noop ls dir nlist get recv "
    "put send append mget mput mdelete hash bell passive reget";
static u8 commandNo(char *name) {
    const char *p=commands;
    u8 i=1,n=strlen(name);
    while(*p) {
        if(!strncmp(name,p,n)&&(!p[n]||p[n]==' '))return i;
        while(*p&&*p!=' ')p++;
        if(*p)p++;
        i++;
    }
    return 0;
}

enum { CMD_INVALID,
    CMD_QUIT, CMD_BYE, CMD_EXIT, CMD_HELP, CMD_QUESTION,
    CMD_OPEN, CMD_CLOSE, CMD_DISCONNECT, CMD_USER, CMD_STATUS,
    CMD_VERBOSE, CMD_PROMPT, CMD_ASCII, CMD_BINARY, CMD_IMAGE,
    CMD_TYPE, CMD_LCD, CMD_LPWD, CMD_LLS, CMD_PWD,
    CMD_CD, CMD_CDUP, CMD_MKDIR, CMD_RMDIR, CMD_DELETE,
    CMD_RENAME, CMD_QUOTE, CMD_SITE, CMD_SYSTEM, CMD_SIZE,
    CMD_MODTIME, CMD_NOOP, CMD_LS, CMD_DIR, CMD_NLIST,
    CMD_GET, CMD_RECV, CMD_PUT, CMD_SEND, CMD_APPEND,
    CMD_MGET, CMD_MPUT, CMD_MDELETE, CMD_HASH, CMD_BELL,
    CMD_PASSIVE, CMD_REGET
};
/* Read directory entries through V7, never assume a zero-terminated
 * 14-byte on-disk name. Skip empty slots and dot names. */
#pragma code-name ("FTPM")
/* Iterative globbing avoids recursion on the 65C02 stack. */
static u8 match(char *p,char *s) {
    char *star=0,*retry=0;
    while(*s) {
        if(*p=='*'){star=++p;retry=s;}
        else if(*p=='?'||*p==*s){p++;s++;}
        else if(star){p=star;s=++retry;}
        else return 0;
    }
    while(*p=='*')p++;
    return !*p;
}

static void localList(char *pattern) {
    u32 pos=0;
    u16 i,n;
    while((n=fs->read(cwd,pos,BUF,512))!=0&&n<=512) {
        pos+=n;
        for(i=0;i+16<=n;i+=16) {
            if(!(BUF[i]|BUF[i+1])||BUF[i+2]=='.')continue;
            memcpy(TX,BUF+i+2,14);TX[14]=0;
            if(!pattern)SHOW(TX);
            else if(match(pattern,TX)) {
                char *s=TX;
                while(*s)addNameByte(*s++);
                addNameByte(10);
            }
        }
    }
}

#pragma code-name ("FTP")
static void closeFTP(void) {
    if(connected){request("QUIT",0);drop();}
}

#pragma code-name ("FTPEX")
static u8 batch(u8 index,char *arg) {
    char *next;
    u8 ok=1;
    if(!*arg)return 0;
    if(strchr(arg,'*')||strchr(arg,'?')) {
        if(strchr(arg,' '))return 0;
        usedNames=overflow=0;
        if(index==CMD_MPUT)localList(arg);
        else if(!transfer(EXPAND,arg,""))return 0;
        if(overflow||!usedNames){text("No match or invalid list\n");return 0;}
        FILES[usedNames]=0;arg=FILES;
    }
    while(*arg) {
        next=split(arg);
        if(!*arg){arg=next;continue;}
        if(strlen(arg)>119||!strcmp(arg,".")||!strcmp(arg,".."))return 0;
        SHOW(arg);
        if(prompting) {
            if(!ask("Continue (y/n)? ",SECRET,0))return 0;
            if(*SECRET!='y'&&*SECRET!='Y'){arg=next;continue;}
        }
        if(index==CMD_MDELETE) {
            if(request("DELE",arg)!=2)ok=0;
        } else if(!transfer(index==CMD_MGET?GET:PUT,arg,""))ok=0;
        if(!connected)break;
        arg=next;
    }
    return ok;
}

/* Return 2 to leave the command interpreter, 1 on success. */
static u8 ftpExecute(char *name) {
    char *arg=split(name),*b;
    u8 i=commandNo(name);
    const char *verb;
    if(!i){text("?Invalid command\n");return 0;}
    if(i<=CMD_EXIT)return 2;
    if(i<=CMD_QUESTION){SHOW(commands);return 1;}
    if(i==CMD_OPEN) {
        b=split(arg);
        if(!dial(arg,b))return 0;
        if(!ask("Name (anonymous): ",INPUT,0))return 0;
        return loginFTP(INPUT,0);
    }
    if(i<=CMD_DISCONNECT){closeFTP();return 1;}
    if(i==CMD_PASSIVE){activeMode^=1;text(activeMode?"Active\n":"Passive\n");return 1;}
    if(i==CMD_REGET){
        if(!connected||asciiMode)return 0;
        b=split(arg);
        resumeMode=1;
        i=transfer(GET,arg,b);
        resumeMode=0;
        return i;
    }
    if(i==CMD_STATUS) {
        text(connected?"Connected ":"Not connected ");
        text(asciiMode?"ASCII ":"binary ");
        text(prompting?"prompt on ":"prompt off ");
        text(activeMode?"active\n":"passive\n");return 1;
    }
    if(i==CMD_VERBOSE||i==CMD_PROMPT||i>=CMD_HASH) {
        if(i==CMD_VERBOSE)verbose^=1;
        if(i==CMD_PROMPT)prompting^=1;
        if(i==CMD_HASH)hashMode^=1;
        if(i==CMD_BELL)bellMode^=1;
        text((i==CMD_VERBOSE?verbose:i==CMD_PROMPT?prompting:i==CMD_HASH?hashMode:bellMode)?"On\n":"Off\n");
        return 1;
    }
    if(i==CMD_LCD)return *arg&&chdir65(arg);
    if(i==CMD_LPWD){SHOW(pathbuf);return 1;}
    if(i==CMD_LLS){localList(0);return 1;}
    if(!connected){text("Not connected\n");return 0;}
    if(i==CMD_USER)return loginFTP(arg,0);
    if(i<=CMD_TYPE) {
        if(i==CMD_TYPE) {
            if(!*arg){text(asciiMode?"ASCII\n":"binary\n");return 1;}
            if(!strcmp(arg,"ascii"))i=CMD_ASCII;
            else if(strcmp(arg,"binary")&&strcmp(arg,"image"))return 0;
        }
        if(request("TYPE",i==CMD_ASCII?"A":"I")!=2)return 0;
        asciiMode=i==CMD_ASCII;
        return 1;
    }
    if(i==CMD_RENAME) {
        b=split(arg);
        return *b&&request("RNFR",arg)==3&&request("RNTO",b)==2;
    }
    if(i==CMD_QUOTE)return *arg&&request(arg,0)==2;
    if(i<=CMD_NOOP) {
        verb=i==CMD_PWD?"PWD":i==CMD_CD?"CWD":i==CMD_CDUP?"CDUP":i==CMD_MKDIR?"MKD":
             i==CMD_RMDIR?"RMD":i==CMD_DELETE?"DELE":i==CMD_SITE?"SITE":i==CMD_SYSTEM?"SYST":
             i==CMD_SIZE?"SIZE":i==CMD_MODTIME?"MDTM":"NOOP";
        return request(verb,arg)==2;
    }
    if(i<=CMD_NLIST)return transfer(i==CMD_NLIST?NAMES:LIST,arg,"");
    if(i>=CMD_MGET)return batch(i,arg);
    b=split(arg);
    return transfer(i<=CMD_RECV?GET:i<=CMD_SEND?PUT:APPEND,arg,b);
}
#pragma code-name ("FTP")

/* Keep the short get/put form used by existing scripts. */
void ftpcmd(char *cmd,char *arg) {
    char *host,*p,*user=0,*pass=0,*word;
    u8 i=1;
    u16 saved=cwd;
    strcpy(SAVED,pathbuf);
    prompting=verbose=1;
    connected=asciiMode=hashMode=bellMode=activeMode=resumeMode=0;
    while(*arg=='-') {
        word=arg;arg=split(arg);
        if(!strcmp(word,"-i"))prompting=0;
        else if(!strcmp(word,"-v"))verbose=1;
        else if(!strncmp(word,"--user=",7))user=word+7;
        else if(!strncmp(word,"--password=",11))pass=word+11;
        else if(!strcmp(word,"--user")){user=arg;arg=split(arg);}
        else if(!strcmp(word,"--password")){pass=arg;arg=split(arg);}
        else {text("ftp [-i] [host [port]]\n");failed=1;return;}
    }
    if(*arg) {
        host=arg;p=split(host);
        if(!strncmp(p,"get ",4)||!strncmp(p,"put ",4)) {
            verbose=0;
            i=dial(host,"")&&loginFTP(user?user:"anonymous",pass)&&ftpExecute(p);
            closeFTP();failed=!i;text(i?"SESSION OK\n":"SESSION ERROR\n");return;
        }
        if(dial(host,p)) {
            if(user)loginFTP(user,pass);
            else if(ask("Name (anonymous): ",INPUT,0))loginFTP(INPUT,0);
        }
    }
    while(ask("ftp> ",INPUT,0)) {
        for(p=INPUT;*p;p++)if(*p>='A'&&*p<='Z')*p+=32;else if(*p==' ')break;
        if(!*INPUT)continue;
        i=ftpExecute(INPUT);
        if(i==2)break;
        if(!i)text("Command failed\n");
        if(bellMode)emit(7);
    }
    closeFTP();
    cwd=saved;strcpy(pathbuf,SAVED);
    failed=0;
}
