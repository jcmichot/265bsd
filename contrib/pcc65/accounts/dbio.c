/* File descriptors are held only during a sequential enumeration. */
int desc[2],left[2],nextpos[2];
char pwbuf[128],grbuf[128];
dbreset(g)
int g;
{
    if (desc[g]>0) close(desc[g]-1);
    desc[g]=0;
    left[g]=0;
    return 0;
}
dbbyte(g)
int g;
{
    char *buf;
    int n;
    buf=pwbuf;
    if (g) buf=grbuf;
    if (!desc[g]) {
        if (g) n=open("/etc/group",0);
        else n=open("/etc/passwd",0);
        if (n<0) return -1;
        desc[g]=n+1;
    }
    if (!left[g]) {
        n=read(desc[g]-1,buf,128);
        if (n<=0) return -1;
        left[g]=n;
        nextpos[g]=0;
    }
    left[g]--;
    n=nextpos[g];
    nextpos[g]=n+1;
    return buf[n]&255;
}
