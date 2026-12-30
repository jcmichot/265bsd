/* IPv4 only. The first valid nameserver in the first 511 bytes wins.
 * PACKET is reused for DNS once the file has been parsed. */
#define CONFIG "/etc/resolv.conf"
static u8 readDNS(u8 *out) {
    u16 ino=fs->find(CONFIG),n;
    char *p=(char*)PACKET;
    if(!ino)return 0;
    n=fs->read(ino,0,p,511);
    if(n>511)return 0;
    p[n]=0;
    while(*p) {
        while(*p==' '||*p=='\t')p++;
        if(!strncmp(p,"nameserver",10)&&(p[10]==' '||p[10]=='\t')) {
            cursor=p+10;
            while(*cursor==' '||*cursor=='\t')cursor++;
            if(parseip(out)&&out[0]&&(!*cursor||strchr(" \t\r\n#;",*cursor)))return 1;
        }
        while(*p&&*p!='\n')p++;
        if(*p)p++;
    }
    return 0;
}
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
static u8 query(char *name,u8 *resolver,u8 *result) {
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
            memcpy(result,P+i+10,4);return 1;
        }
        i+=10+len;
    }
    return 0;
}
