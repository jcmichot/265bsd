/* Statement counts in first execution order. Saturate signed counts. */
int plines[64],phits[64],pcount;
int z80(n)
int n;
{
    int i;
    i=0;
    while(i<pcount && plines[i]!=n)i++;
    if(i==64)return 0;
    if(i==pcount){
        plines[i]=n;
        pcount++;
    }
    if(phits[i]<32767)phits[i]++;
    return 0;
}
int z81(n)
int n;
{
    int i;
    i=0;
    while(i<pcount){
        putchar(76);
        pnumber(plines[i]);
        putchar(32);
        pnumber(phits[i]);
        putchar(10);
        i++;
    }
    return 0;
}
