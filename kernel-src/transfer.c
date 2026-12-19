/* Cleared by startup with the other Language Card tables. */
#pragma bss-name ("TASKDATA")
/* Sessions simples, déclenchées localement. Pas de démon persistant.
 * Seul /pub est publié, sans accès aux commandes du noyau à distance. */
#pragma code-name ("TRANSFER")
#pragma rodata-name ("TRANSFERR")
#include "socket.h"
#include <stdlib.h>
#define RX ((char*)0xb000u)
#define TX ((char*)0xb100u)
#define CHUNK ((u8*)0xb200u)
#define BUF ((u8*)0xb400u)
static u8 peer[4];
static u16 off,avail;
static u8 sendtext(const char *s) {return sendbuf(CTRL,s,strlen(s));}
static u8 connectto(u16 s,u16 port) {
    u16 t=POLLS;
    if(!openport(s,ephemeral(),1))return 0;
    target(s,peer,port);
    if(!op(s,4))return 0;
    while(--t) {
        if(rd(s+3)==0x17 || (rd(s+3)==0x1c && stable(s+38)))return 1;
        if(rd(s+2)&8)break;
    }
    return 0;
}
static u8 listenon(u16 s,u16 port) {
    return openport(s,port,1)&&op(s,2);
}
static u8 acceptone(u16 s) {
    u16 limit=60000u;
    while(--limit) if(rd(s+3)==0x17 || (rd(s+3)==0x1c && stable(s+38)))return 1;
    return 0;
}
static void disconnect(u16 s) {
    op(s,8);op(s,16);
}
/* FIFO de contrôle indépendante du tampon de données FTP. */
static int getcnet(u8 wait) {
    u16 t=60000u;
    u8 state;
    while(off==avail) {
        off=0;avail=recvbuf(CTRL,CHUNK,256);
        if(avail)break;
        state=rd(CTRL+3);
        if(state==0||state==0x1c||!--t)return -1;
        if(!wait)return -2;
    }
    return CHUNK[off++];
}
static int telchar(u8 wait) {
    int c,opt;
    u8 reply[3];
    for(;;) {
        c=getcnet(wait);
        if(c!=255)return c;
        c=getcnet(1);
        if(c==255)return 255;
        if(c<0)return -1;
        if(c>=251&&c<=254) {
            opt=getcnet(1);if(opt<0)return -1;
            if(c==251||c==253) {
                reply[0]=255;reply[1]=c==251?254:252;reply[2]=opt;
                if(!sendbuf(CTRL,reply,3))return -1;
            }
        } else if(c==250) {
            do {
                c=getcnet(1);if(c<0)return -1;
            } while(c!=255||getcnet(1)!=240);
        }
    }
}
static u8 netline(u8 tel) {
    u8 n=0;
    int c;
    for(;;) {
        c=tel?telchar(1):getcnet(1);
        if(c<0)return 0;
        if(c==10) {RX[n]=0;return 1;}
        if(c==8||c==127) {if(n)n--;}
        else if(c>=32 && c<127) {
            if(n>=200)return 0;
            RX[n++]=c;
        }
    }
}
static u8 telnet(void) {
    int c;
    u8 k;
    text("TELNET CTRL-] TO QUIT\n");flush();
    for(;;) {
        c=telchar(0);
        if(c==-1)return 1;
        if(c==10||(c>=32&&c<=126))emit(c);
        if(c==10||off==avail)flush();
        k=REG(0xc000);
        if(k&128) {
            REG(0xc010)=0;k&=127;
            if(k==29)return 1;
            if(k==13) {if(!sendtext("\r\n"))return 0;}
            else if(!sendbuf(CTRL,&k,1))return 0;
        }
    }
}
static u8 monitor(void) {
    if(!sendtext("2.65BSD STATUS\r\n"))return 0;
    while(sendtext("> ") && netline(1)) {
        if(!strcmp(RX,"quit"))return sendtext("Bye\r\n");
        if(!strcmp(RX,"uname"))sendtext("2.65BSD\r\n");
        else if(!strcmp(RX,"pwd"))sendtext("/pub\r\n");
        else sendtext("help uname pwd quit\r\n");
    }
    return 0;
}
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
    if(!netline(0)||RX[0]!=digit||strlen(RX)<4)return 0;
    if(RX[3]=='-') {
        memcpy(code,RX,3);code[3]=' ';
        do { if(!netline(0))return 0; } while(strncmp(code,RX,4));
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
/* Le client publie le fichier seulement après 226. */
static u16 download(void) {
    u16 used=0,n,t=POLLS;
    u8 state;
    while(--t) {
        if(used<3072) {
            n=recvbuf(DATA,BUF+used,3072-used);
            if(n) {used+=n;t=POLLS;continue;}
        }
        if(stable(DATA+38))return BAD;
        state=rd(DATA+3);
        if(state==0x1c||state==0)return used;
    }
    return BAD;
}
static u8 ftp(char *arg) {
    u8 get;
    u16 port,ino,n=0;
    char *file;
    if(!strncmp(arg,"get ",4))get=1;
    else if(!strncmp(arg,"put ",4))get=0;
    else return 0;
    file=arg+4;
    if(!filename(file))return 0;
    ino=fs->find(file);
    if((get&&ino)||(!get&&(!ino||fs->mode(ino)&DIR)))return 0;
    if(!ftpcode('2')||!sendtext("USER anonymous\r\n")||!netline(0))return 0;
    if(*RX=='3') {
        if(!sendtext("PASS apple@local\r\n")||!ftpcode('2'))return 0;
    } else if(*RX!='2') return 0;
    if(!sendtext("TYPE I\r\n")||!ftpcode('2')||
       !sendtext("EPSV\r\n")||!ftpcode('2'))return 0;
    cursor=strstr(RX,"(|||");
    if(!cursor)return 0;
    cursor+=4;
    if(!decimal(65535u,&port)||!port||*cursor!='|'||!connectto(DATA,port))return 0;
    strcpy(TX,get?"RETR ":"STOR ");strcat(TX,file);strcat(TX,"\r\n");
    if(!sendtext(TX)||!ftpcode('1'))return 0;
    if(get) n=download();
    else if(!transmit(ino))return 0;
    disconnect(DATA);
    if(n==BAD||!ftpcode('2'))return 0;
    sendtext("QUIT\r\n");
    return !get||storefile(file,BUF,n,0);
}
static u8 samepeer(void) {
    u8 i;
    for(i=0;i<4;i++)if(rd(CTRL+12+i)!=rd(DATA+12+i))return 0;
    return 1;
}
static u8 ftpd(void) {
    u8 auth=0,passive=0,ok;
    u16 ino,n;
    if(!sendtext("220 2.65BSD anonymous read-only\r\n"))return 0;
    while(netline(0)) {
        if(!strcmp(RX,"QUIT"))return sendtext("221 Bye\r\n");
        if(!strcmp(RX,"USER anonymous")) {
            auth=1;sendtext("331 Guest password\r\n");continue;
        }
        if(auth==1&&!strncmp(RX,"PASS ",5)) {
            auth=2;sendtext("230 Guest\r\n");continue;
        }
        if(auth!=2) {sendtext("530 Anonymous only\r\n");continue;}
        if(!strcmp(RX,"SYST"))sendtext("215 UNIX Type: L8\r\n");
        else if(!strncmp(RX,"TYPE ",5))sendtext("200 OK\r\n");
        else if(!strcmp(RX,"PWD"))sendtext("257 \"/\"\r\n");
        else if(!strcmp(RX,"EPSV")) {
            passive=listenon(DATA,49180u);
            sendtext(passive?"229 Entering Extended Passive Mode (|||49180|)\r\n":"425 No socket\r\n");
        } else if(passive&&(!strncmp(RX,"RETR ",5)||!strcmp(RX,"NLST"))) {
            passive=0;ok=0;
            if(!acceptone(DATA)||!samepeer()) {
                disconnect(DATA);sendtext("425 Data connection\r\n");continue;
            }
            if(*RX=='R' && filename(RX+5)) {
                strcpy(TX,"/pub/");strcat(TX,RX+5);
                ino=fs->find(TX);
                if(ino&&!(fs->mode(ino)&DIR)) {
                    sendtext("150 Binary transfer\r\n");ok=transmit(ino);
                }
            } else if(*RX=='N') {
                ino=fs->find("/pub");
                if(ino) {
                    sendtext("150 Names\r\n");ok=1;
                    for(n=32;n<fs->size(ino);n+=16) {
                        if(fs->read(ino,n,BUF,16)!=16){ok=0;break;}
                        if(BUF[0]||BUF[1]) {
                            BUF[16]=0;
                            strcpy(TX,(char*)BUF+2);strcat(TX,"\r\n");
                            if(!sendbuf(DATA,TX,strlen(TX))) {ok=0;break;}
                        }
                    }
                }
            }
            disconnect(DATA);
            sendtext(ok?"226 Done\r\n":"550 File unavailable\r\n");
        } else sendtext("502 Read only, use EPSV\r\n");
    }
    return 0;
}
void transfercmd(char *cmd,char *arg) {
    u8 server=strchr(cmd,'d')!=0,tel=!strncmp(cmd,"tel",3),ok=0;
    u16 port=tel?23:21;
    off=avail=0;
    cursor=arg;
    if(!slot||!init()) {text("W5100 ABSENT\n");failed=1;return;}
    if(server) {
        if(*arg&&(!decimal(65535u,&port)||!port||*cursor))goto done;
        if(!listenon(CTRL,port))goto done;
        text("LISTENING ON ");number(port);emit(10);flush();
        if(!acceptone(CTRL))goto done;
        ok=tel?monitor():ftpd();
    } else {
        if(!parseip(peer))goto done;
        if(tel && *cursor==' ') {cursor++;if(!decimal(65535u,&port)||!port)goto done;}
        if((tel&&*cursor)||(!tel&&*cursor!=' '))goto done;
        if(!connectto(CTRL,port))goto done;
        ok=tel?telnet():ftp(cursor+1);
    }
done:
    disconnect(DATA);disconnect(CTRL);
    failed=!ok;text(ok?"SESSION OK\n":"SESSION ERROR\n");
}
