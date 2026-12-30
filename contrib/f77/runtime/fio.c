/* Sequential formatted I/O for the native narrow PCC ABI.
 * Fixed unit table: 5/6 are console in/out, 1..15 other units.
 * File descriptors are opened lazily after OPEN, to choose read/write
 * from the first transfer. REWIND/BACKSPACE reopen read-only streams
 * because the frozen X80 libc does not export lseek. */
char fpaths[768],fpath[48],ibuf[1];
short ifds[16],funit;
short fmodes[16],fpos[16],fstart[16],fprev[16];
short fplen,fend;

int fioclose(u)
int u;
{
    if(fmodes[u]){
        if(close(ifds[u])<0)return fiofail(1);
        fmodes[u]=0;
    }
    return 0;
}
int fiopath(c)
int c;
{
    if(fplen>=47||c<=0||c>127)return fiofail(2);
    fpath[fplen++]=c;
    fpath[fplen]=0;
    return 0;
}
int fioattach(u)
int u;
{
    int i,base;
    if(u==5||u==6||!fplen)return fiofail(3);
    fioclose(u);
    base=u*48;
    for(i=0;i<=fplen;i++)fpaths[base+i]=fpath[i];
    fpos[u]=0;fstart[u]=0;fprev[u]=0;
    return 0;
}
int fiobegin(u,m)
int u,m;
{
    int fd;
    if(u==5&&m==1)return 0;
    if(u==6&&m==2)return 0;
    if(u==5||u==6||!fpaths[u*48])return fiofail(4);
    if(fmodes[u]==m)return 0;
    if(fmodes[u])return fiofail(5);
    fd=open(fpaths+u*48,m-1);
    if(fd<0)return fiofail(6);
    ifds[u]=fd;fmodes[u]=m;
    return 0;
}
int fioin()
{
    int c,u;
    u=funit;
    if(u==5)c=getchar();
    else{
        if(read(ifds[u],ibuf,1)!=1)return -1;
        c=ibuf[0]&127;
        if(fpos[u]==32767)return fiofail(7);
        fpos[u]++;
        if(c==10){fprev[u]=fstart[u];fstart[u]=fpos[u];}
    }
    fend=c==10;
    return c;
}
/* Signed 16-bit list-directed or fixed-width integer input. Accept
 * full INT16_MIN by keeping the accumulator negative. */
int fioget()
{
    int c,n,neg,d,remaining,seen,fixed;
    remaining=fiogetw();fixed=remaining;n=0;neg=0;seen=0;
    c=fioin();
    while(c==32||c==9||(!remaining&&(c==10||c==13||c==44))){
        if(remaining&&!--remaining)return fiofail(8);
        c=fioin();
    }
    if(c==45||c==43){neg=c==45;if(remaining&&!--remaining)return fiofail(9);c=fioin();}
    while(c>=48&&c<=57){
        d=c-48;
        if(n<-3276||(n==-3276&&d>(neg?8:7)))return fiofail(10);
        n=n*10-d;seen=1;
        if(remaining&&!--remaining)break;
        c=fioin();
    }
    if(!seen)return fiofail(11);
    if(remaining){
        while(remaining>0){
            if(c!=32)return fiofail(12);
            remaining--;if(remaining)c=fioin();
        }
    }else if(!fixed&&c>=0&&c!=32&&c!=9&&c!=10&&c!=13&&c!=44)return fiofail(13);
    return neg?n:-n;
}
int fiorewind(u)
int u;
{
    if(u==5||u==6||!fpaths[u*48])return fiofail(14);
    fioclose(u);fpos[u]=0;fstart[u]=0;fprev[u]=0;
    return 0;
}
int fioback(u)
int u;
{
    int target,old;
    if(fmodes[u]!=1)return fiofail(15);
    target=fstart[u];
    if(fpos[u]==target)target=fprev[u];
    old=funit;funit=u;
    fiorewind(u);fiobegin(u,1);
    while(fpos[u]<target)if(fioin()<0)return fiofail(16);
    funit=old;
    return 0;
}
int fiocmd(n)
int n;
{
    int op,u;
    if(n>=1000)return fioput(n-1000);
    if(n<100){
        if(n==10){fplen=0;fpath[0]=0;}
        else if(n==2)fioput(32);
        else if(n==3){fioput(10);fioact(0,0);}
        else if(n==4)fioput(10);
        else if(n==5){while(!fend&&fioin()>=0);fioact(0,0);}
        else return fiofail(17);
        return 0;
    }
    op=n/100;u=n%100;
    if(u<1||u>15)return fiofail(18);
    if(op==1||op==7){
        funit=u;fend=0;
        fiobegin(u,op==1?2:1);
        fiooutset(u,ifds[u]);
        return fioact(1,u);
    }
    if(op==2)return fioattach(u);
    if(op==3)return fioclose(u);
    if(op==4)return fiorewind(u);
    if(op==5){if(fmodes[u]!=2)return fiofail(19);return fioclose(u);}
    if(op==6)return fioback(u);
    return fiofail(20);
}
