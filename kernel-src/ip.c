#pragma code-name ("IP")
#pragma rodata-name ("IPR")
#include "socket.h"
static u8 resolver[4],server[4],offer[4],broadcast[4]={255,255,255,255};
static u16 xid=0x6520;
#define P (PACKET+8)
static u16 be(u8 *p) {return ((u16)p[0]<<8)|p[1];}
static void set16(u8 *p,u16 x) {p[0]=x>>8;p[1]=x;}
static u16 reply(u8 *peer,u16 port) {
    u16 t=POLLS,n;
    while(--t && !stable(CTRL+38)) {}
    if(!t||recvbuf(CTRL,PACKET,8)!=8||be(PACKET+4)!=port) return 0;
    n=be(PACKET+6);
    if(!n||n>1500||(peer&&memcmp(peer,PACKET,4)))return 0;
    return recvbuf(CTRL,P,n)==n?n:0;
}
/* Consommer un nom DNS, sans suivre les pointeurs de compression. */
static u16 skipname(u16 p,u16 n) {
    u8 v;
    while(p<n) {
        v=P[p++];
        if(!v)return p;
        if((v&192)==192)return p<n?p+1:0;
        if(v>63)return 0;
        p+=v;
    }
    return 0;
}
static u8 query(char *name) {
    char *label;
    u16 i=12,k,n,len;
    if(!*name||strlen(name)>126||!init()||!openport(CTRL,ephemeral(),2))return 0;
    memset(P,0,12);set16(P,++xid);P[2]=1;P[5]=1;
    while(*name) {
        label=name;while(*name&&*name!='.')name++;
        k=name-label;
        if(!k||k>63)return 0;
        P[i++]=k;memcpy(P+i,label,k);i+=k;
        if(*name)name++;
    }
    P[i++]=0;set16(P+i,1);set16(P+i+2,1);i+=4;
    target(CTRL,resolver,53);
    if(!sendbuf(CTRL,P,i))return 0;
    n=reply(resolver,53);
    if(n<12||be(P)!=xid||(P[2]&0x82)!=0x80||(P[3]&15)||be(P+4)!=1)return 0;
    k=be(P+6);i=skipname(12,n);if(!i)return 0;
    i+=4;
    while(k--) {
        i=skipname(i,n);if(!i||i+10>n)return 0;
        len=be(P+i+8);if(len>n-i-10)return 0;
        if(be(P+i)==1&&be(P+i+2)==1&&len==4) {
            text("A ");dotted(P+i+10);emit(10);return 1;
        }
        i+=10+len;
    }
    return 0;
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
void ipcmd(char *cmd,char *arg) {
    u8 backup[16],ok=0;
    if(!slot) {text("W5100 ABSENT\n");failed=1;return;}
    if(!strcmp(cmd,"dns")) {
        cursor=arg;
        if(*arg) {
            if(!parseip(backup)||*cursor) {text("BAD DNS\n");return;}
            memcpy(resolver,backup,4);
        }
        text("DNS ");dotted(resolver);emit(10);return;
    }
    if(!strcmp(cmd,"dhcp")) {
        memcpy(backup,ip,4);memcpy(backup+4,gw,4);
        memcpy(backup+8,mask,4);memcpy(backup+12,resolver,4);
        memset(ip,0,4);memset(gw,0,4);memset(mask,0,4);memset(resolver,0,4);
        xid++;
        if(init()&&openport(CTRL,68,2)&&exchange(1)&&exchange(3)) {
            memcpy(ip,offer,4);text("DHCP BOUND ");dotted(ip);emit(10);ok=1;
        } else {
            memcpy(ip,backup,4);memcpy(gw,backup+4,4);
            memcpy(mask,backup+8,4);memcpy(resolver,backup+12,4);
        }
        init();
    } else if(resolver[0]) ok=query(arg);
    op(CTRL,16);
    if(!ok) {text("IP ERROR\n");failed=1;}
}
