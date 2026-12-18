/* One compression block at a time. The length counter counts bytes
 * before padding, even for streams split across spool blocks. */
#include "v7input.h"
static u8 data[64];
#ifdef CKSUM
static u32 crc;
static void feed(u8 byte){
    u8 i;
    crc^=(u32)byte<<24;
    for(i=0;i<8;i++)
        crc=(crc<<1)^((crc&0x80000000UL)?0x04c11db7UL:0UL);
}
#else
#define R(x,n) (((x)>>(n))|((x)<<(32-(n))))
#ifdef SHA1
#define WORDS 5
#define TITLE "SHA1 ("
static const u32 initial[]={0x67452301UL,0xefcdab89UL,0x98badcfeUL,0x10325476UL,0xc3d2e1f0UL};
#else
#define WORDS 8
#define TITLE "SHA256 ("
static const u32 initial[]={0x6a09e667UL,0xbb67ae85UL,0x3c6ef372UL,0xa54ff53aUL,
    0x510e527fUL,0x9b05688cUL,0x1f83d9abUL,0x5be0cd19UL};
static const u32 k[]={
0x428a2f98UL, 0x71374491UL, 0xb5c0fbcfUL, 0xe9b5dba5UL,
0x3956c25bUL, 0x59f111f1UL, 0x923f82a4UL, 0xab1c5ed5UL,
0xd807aa98UL, 0x12835b01UL, 0x243185beUL, 0x550c7dc3UL,
0x72be5d74UL, 0x80deb1feUL, 0x9bdc06a7UL, 0xc19bf174UL,
0xe49b69c1UL, 0xefbe4786UL, 0x0fc19dc6UL, 0x240ca1ccUL,
0x2de92c6fUL, 0x4a7484aaUL, 0x5cb0a9dcUL, 0x76f988daUL,
0x983e5152UL, 0xa831c66dUL, 0xb00327c8UL, 0xbf597fc7UL,
0xc6e00bf3UL, 0xd5a79147UL, 0x06ca6351UL, 0x14292967UL,
0x27b70a85UL, 0x2e1b2138UL, 0x4d2c6dfcUL, 0x53380d13UL,
0x650a7354UL, 0x766a0abbUL, 0x81c2c92eUL, 0x92722c85UL,
0xa2bfe8a1UL, 0xa81a664bUL, 0xc24b8b70UL, 0xc76c51a3UL,
0xd192e819UL, 0xd6990624UL, 0xf40e3585UL, 0x106aa070UL,
0x19a4c116UL, 0x1e376c08UL, 0x2748774cUL, 0x34b0bcb5UL,
0x391c0cb3UL, 0x4ed8aa4aUL, 0x5b9cca4fUL, 0x682e6ff3UL,
0x748f82eeUL, 0x78a5636fUL, 0x84c87814UL, 0x8cc70208UL,
0x90befffaUL, 0xa4506cebUL, 0xbef9a3f7UL, 0xc67178f2UL,
};
#endif
static u32 state[WORDS],w[80];
static void compress(void){
    static u32 a,b,c,d,e,t;
    u8 i,j;
#ifdef SHA256
    static u32 f,g,h,x,y;
    f=state[5];g=state[6];h=state[7];
#endif
    a=state[0];b=state[1];c=state[2];d=state[3];e=state[4];
    for(i=j=0;i<16;i++,j+=4)
        w[i]=((u32)data[j]<<24)|((u32)data[j+1]<<16)|((u32)data[j+2]<<8)|data[j+3];
#ifdef SHA1
    for(i=16;i<80;i++){
        t=w[i-3]^w[i-8]^w[i-14]^w[i-16];
        w[i]=R(t,31);
    }
    for(i=0;i<80;i++){
        if(i<20)t=((b&c)^(~b&d))+0x5a827999UL;
        else if(i<40)t=(b^c^d)+0x6ed9eba1UL;
        else if(i<60)t=((b&c)^(b&d)^(c&d))+0x8f1bbcdcUL;
        else t=(b^c^d)+0xca62c1d6UL;
        t+=R(a,27)+e+w[i];
        e=d;d=c;c=R(b,2);b=a;a=t;
    }
#else
    for(i=16;i<64;i++){
        x=w[i-15];y=w[i-2];
        w[i]=w[i-16]+w[i-7]+(R(x,7)^R(x,18)^(x>>3))+(R(y,17)^R(y,19)^(y>>10));
    }
    for(i=0;i<64;i++){
        t=h+(R(e,6)^R(e,11)^R(e,25))+((e&f)^(~e&g))+k[i]+w[i];
        x=(R(a,2)^R(a,13)^R(a,22))+((a&b)^(b&c)^(a&c));
        h=g;g=f;f=e;e=d+t;d=c;c=b;b=a;a=t+x;
    }
    state[5]+=f;state[6]+=g;state[7]+=h;
#endif
    state[0]+=a;state[1]+=b;state[2]+=c;state[3]+=d;state[4]+=e;
}
#endif

static int digest(char *name,u8 quiet){
    int n;
    u8 i;
    u32 len;
    source=available=indexIn=0;
    position=limit=0;
    if(!openInput(name))return 1;
#ifdef CKSUM
    crc=0;
    while((n=readInput(data,64))>0)
        for(i=0;i<n;i++)feed(data[i]);
    if(n<0)return 1;
    for(len=position;len;len>>=8)feed((u8)len);
    dec80(~crc,1);putchar(' ');dec80(position,1);
    if(name){putchar(' ');outs(name);}
#else
    memcpy(state,initial,sizeof(state));
    while((n=readInput(data,64))==64)compress();
    if(n<0)return 1;
    data[n++]=128;
    memset(data+n,0,64-n);
    if(n>56){compress();memset(data,0,64);}
    data[59]=(u8)(position>>29);
    len=position<<3;
    for(i=64;i>60;len>>=8)data[--i]=(u8)len;
    compress();
    if(name&&!quiet){outs(TITLE);outs(name);outs(") = ");}
    for(i=0;i<WORDS;i++){
        len=state[i];
        for(n=0;n<8;n++){
            putchar("0123456789abcdef"[(u8)(len>>28)]);
            len<<=4;
        }
    }
#endif
    putchar('\n');
    return 0;
}
int program(int argc,char **argv){
    int i=1,bad=0;
    u8 q=0;
    char *name;
#ifndef CKSUM
    if(i<argc&&!strcmp(argv[i],"-q")){q=1;i++;}
#endif
    do{
        name=i<argc&&strcmp(argv[i],"-")?argv[i]:0;
        if(digest(name,q)){
            outs(name?name:"stdin");puts80(": read error");bad=1;
        }
    }while(++i<argc);
    return bad;
}
