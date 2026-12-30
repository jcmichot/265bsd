/* Minimal output runtime: ordinary PRINT need not link file management
 * or integer input. File output shares the descriptors owned by fio.c. */
short ofd,ounit,oactive,owidth;
char obuf[1];
int fiofail(code)
int code;
{
    printf("FORTRAN I/O ERROR %d\n",code);
    exit(1);
    return 0;
}
int fioput(c)
int c;
{
    int n;
    if(!oactive||ounit==6){putchar(c);return 0;}
    obuf[0]=c;
    n=write(ofd,obuf,1);
    if(n!=1){printf("FD %d U %d R %d\n",ofd,ounit,n);return fiofail(99);}
    return 0;
}
/* Newlines produced by the single-item legacy output routines are
 * suppressed inside a managed record; the transfer pass ends it. */
int fiochar(c)
int c;
{
    if(oactive&&c==10)return 0;
    return fioput(c);
}
int fiowidth(n)
int n;
{
    owidth=n;return 0;
}
int fiopad(n)
int n;
{
    int i;
    if(!owidth)return 1;
    if(n>owidth){
        for(i=0;i<owidth;i++)fioput(42);
        owidth=0;return 0;
    }
    for(i=n;i<owidth;i++)fioput(32);
    owidth=0;return 1;
}

/* Accessor functions avoid external data declarations, which the
 * reference PCC incorrectly emits as duplicate definitions. */
int fiooutset(u,fd)
int u,fd;
{
    ofd=fd;return 0;
}
int fioact(active,u)
int active,u;
{
    oactive=active;ounit=u;owidth=0;return 0;
}
int fiogetw()
{
    int n;
    n=owidth;owidth=0;return n;
}
