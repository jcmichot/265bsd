#pragma code-name ("IP")
#pragma rodata-name ("IPR")
#include "socket.h"
static u8 resolver[4],server[4],offer[4],broadcast[4]={255,255,255,255};
static u16 xid=0x6520;
#include "resolv.inc"

/* dns and DHCP own this small generated file. Avoid unnecessary writes. */
static u8 saveDNS(void) {
    char *p=(char*)PACKET+11;
    u8 i,v;
    strcpy((char*)PACKET,"nameserver ");
    for(i=0;i<4;i++) {
        v=resolver[i];
        if(v>=100)*p++='0'+v/100;
        if(v>=10)*p++='0'+v/10%10;
        *p++='0'+v%10;
        *p++=i==3?'\n':'.';
    }
    return storefile(CONFIG,PACKET,p-(char*)PACKET,0)!=0;
}
static u8 exchange(u8 type) {
    u16 n,i=240;
    u8 opt,len,received=0,id=0;
    u8 options[4]={1,3,6,51};
    memset(P,0,300);P[0]=1;P[1]=1;P[2]=6;P[4]=0x65;P[5]=2;
    set16(P+6,xid);P[10]=128;memcpy(P+28,mac,6);
    P[236]=99;P[237]=130;P[238]=83;P[239]=99;
    P[i++]=53;P[i++]=1;P[i++]=type;
    if(type==3) {
        P[i++]=50;P[i++]=4;memcpy(P+i,offer,4);i+=4;
        P[i++]=54;P[i++]=4;memcpy(P+i,server,4);i+=4;
    }
    P[i++]=55;P[i++]=4;memcpy(P+i,options,4);P[i+4]=255;
    target(CTRL,broadcast,67);
    if(!sendbuf(CTRL,P,300))return 0;
    n=reply(0,67);
    if(n<244||P[0]!=2||be(P+4)!=0x6502||be(P+6)!=xid||
       memcmp(P+28,mac,6)||be(P+236)!=0x6382||be(P+238)!=0x5363)return 0;
    i=240;
    while(i<n) {
        opt=P[i++];if(opt==255)break;
        if(!opt)continue;
        if(i==n)return 0;
        len=P[i++];if(len>n-i)return 0;
        if(opt==53&&len==1)received=P[i];
        if(opt==54&&len==4) {
            if(type==3&&memcmp(server,P+i,4))return 0;
            memcpy(server,P+i,4);id=1;
        }
        if(len>=4) {
            if(opt==1)memcpy(mask,P+i,4);
            if(opt==3)memcpy(gw,P+i,4);
            if(opt==6)memcpy(resolver,P+i,4);
        }
        i+=len;
    }
    if(!id||received!=(type==1?2:5)||!P[16])return 0;
    if(type==1)memcpy(offer,P+16,4);
    return !memcmp(P+16,offer,4);
}
#include "rcnet.inc"
void ipcmd(char *cmd,char *arg) {
    u8 backup[16],ok=0,dns[4],mode;
    dns[0]=0;
    failed=1;
    if(!readDNS(resolver))memset(resolver,0,4);
    if(!strcmp(cmd,"dns")) {
        cursor=arg;
        if(*arg) {
            if(EUID||!parseip(backup)||!backup[0]||*cursor) {text("BAD DNS\n");return;}
            memcpy(resolver,backup,4);
            if(!saveDNS()){text("DNS WRITE ERROR\n");return;}
        }
        failed=0;text("DNS ");dotted(resolver);emit(10);return;
    }
    if(!strcmp(cmd,"dhcp")&&*arg) {
        if(EUID||strcmp(arg,"-r")){text("dhcp [-r] (root)\n");return;}
        mode=configure(dns);
        if(!mode){text("ue0: CHECK CARD OR /etc/rc.conf\n");return;}
        if(mode==1){failed=0;return;}
    }
    if(!slot){text("W5100 ABSENT\n");return;}
    if(!strcmp(cmd,"dhcp")) {
        if(EUID){text("ROOT ONLY\n");return;}
        memcpy(backup,ip,4);memcpy(backup+4,gw,4);
        memcpy(backup+8,mask,4);memcpy(backup+12,resolver,4);
        memset(ip,0,4);memset(gw,0,4);memset(mask,0,4);memset(resolver,0,4);
        xid++;
        if(init()&&openport(CTRL,68,2)&&exchange(1)&&exchange(3)) {
            memcpy(ip,offer,4);text("DHCP BOUND ");dotted(ip);emit(10);ok=1;
            if(dns[0])memcpy(resolver,dns,4);
            if(resolver[0]&&memcmp(resolver,backup+12,4)&&!saveDNS()){
                text("DNS WRITE ERROR\n");ok=0;
            }
        } else {
            memcpy(ip,backup,4);memcpy(gw,backup+4,4);
            memcpy(mask,backup+8,4);memcpy(resolver,backup+12,4);
        }
        init();
    } else if(resolver[0]&&query(arg,resolver,backup)){
        text("A ");dotted(backup);emit(10);ok=1;
    }
    failed=!ok;
    op(CTRL,16);
    if(!ok) {text("IP ERROR\n");failed=1;}
}
