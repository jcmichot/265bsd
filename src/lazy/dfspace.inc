/* cc65 has 32-bit longs. Eight bytes hold the counter, the ninth byte
 * carries intermediate products for rounding and percentage calculations. */
typedef unsigned char Count[9];
static Count total64,free64,avail64,used64,temp64,denom64;
static char digits64[24];
extern void requestSpace(void);

static void decode(Count n,const u8 *p,u8 big) {
    u8 i;
    for(i=0;i<8;i++) n[i]=p[big?7-i:i];
    n[8]=0;
}
static u8 nonzero(const Count n) {
    u8 i=9;
    while(i--) if(n[i])return 1;
    return 0;
}
static int compare64(const Count a,const Count b) {
    u8 i=9;
    while(i--) if(a[i]!=b[i])return (int)a[i]-b[i];
    return 0;
}
static void subtract64(Count a,const Count b) {
    u8 i;
    u16 borrow=0;
    for(i=0;i<9;i++){
        borrow=(u16)a[i]-b[i]-borrow;
        a[i]=(u8)borrow;
        borrow=borrow>>15;
    }
}
static void add64(Count a,const Count b) {
    u8 i;
    u16 sum=0;
    for(i=0;i<9;i++){
        sum+=a[i]+b[i];
        a[i]=(u8)sum;
        sum>>=8;
    }
}
/* Sector dimensions are 32-bit fields. Reject impossible products. */
static u8 scale64(Count a,u32 factor) {
    if(!factor)return 0;
    memcpy(temp64,a,9);
    memset(a,0,9);
    for(;;){
        if(factor&1)add64(a,temp64);
        if(a[8])return 0;
        factor>>=1;
        if(!factor)return 1;
        add64(temp64,temp64);
        if(temp64[8])return 0;
    }
}
static u16 divide64(Count a,u16 divisor) {
    u8 i=9;
    u32 remainder=0;
    while(i--){
        remainder=(remainder<<8)+a[i];
        a[i]=(u8)(remainder/divisor);
        remainder%=divisor;
    }
    return (u16)remainder;
}
static char *decimal64(Count n) {
    char *p=digits64+23;
    *p=0;
    do { *--p='0'+divide64(n,10); } while(nonzero(n));
    return p;
}
static void column64(const char *s,u8 width) {
    u8 len=strlen(s);
    if(len>=width)emit(' ');
    while(len++<width)emit(' ');
    text(s);
}
static void print64(Count n,u8 width,u8 nodes) {
    u8 unit=0;
    u16 rem=0,base=nodes?1000:1024;
    char *s;
    memcpy(temp64,n,9);
    if(!h || nodes){
        if(!nodes)divide64(temp64,512);
        s=decimal64(temp64);
        if(!h || strlen(s)<width){column64(s,width);return;}
        memcpy(temp64,n,9);
    }
    while(temp64[2]||temp64[3]||temp64[4]||temp64[5]||temp64[6]||temp64[7]||
          *(u16*)temp64>=base){
        rem=divide64(temp64,base);
        unit++;
    }
    if(!unit){dec80(*(u16*)temp64,width-1);emit('B');return;}
    if(nodes){
        dec80(*(u16*)temp64,width-1);emit(" kMGTPE"[unit]);return;
    }
    dec80(*(u16*)temp64,width-5);
    emit('.');emit('0'+(u8)((rem*10)/1024));
    emit(" KMGTPE"[unit]);text("iB");
}
static void stats64(u8 nodes) {
    u8 pct=0;
    memcpy(used64,total64,9);
    subtract64(used64,free64);
    print64(total64,nodes?7:(h?9:18),nodes);
    print64(used64,nodes?6:(h?9:18),nodes);
    print64(nodes?free64:avail64,nodes?6:(h?9:18),nodes);
    memcpy(denom64,used64,9);
    add64(denom64,nodes?free64:avail64);
    if(!nonzero(denom64)){text("    -");return;}
    memset(temp64,0,9);
    for(pct=0;pct<100;pct++)add64(temp64,used64);
    pct=0;
    while(compare64(temp64,denom64)>=0){
        subtract64(temp64,denom64);
        pct++;
    }
    dec80(pct+nonzero(temp64),4);emit('%');
}
static u8 remoteSpace(void) {
    u8 kind,i,ok;
    static u8 raw[49];
    requestSpace();
    memcpy(raw,(void*)0x6900,sizeof raw);
    kind=raw[48];
    ok=(kind==18 || kind==7 || kind==3);
    if(ok){
        decode(total64,raw,kind==18);
        decode(free64,raw+(kind==7?16:8),kind==18);
        decode(avail64,raw+(kind==18?16:8),kind==18);
        if(kind!=18){
            for(i=kind==7?24:16;i<(kind==7?32:24);i+=4){
                u32 factor=*(u32*)(raw+i);
                if(!scale64(total64,factor)||!scale64(free64,factor)||
                   !scale64(avail64,factor))ok=0;
            }
        }
        if(compare64(total64,free64)<0 || compare64(free64,avail64)<0)ok=0;
    }
    field(proName(),12);
    if(h||!inodes){
        if(ok)stats64(0);
        else text(h?"        -        -        -    -":"                 -                 -                 -    -");
    }
    if(inodes){
        if(kind==18){
            decode(total64,raw+24,1);
            decode(free64,raw+32,1);
        }
        if(kind==18 && nonzero(total64) && compare64(total64,free64)>=0)stats64(1);
        else text("      -     -     -    -");
    }
    emit(' ');puts80(os->point);
    return !ok;
}
