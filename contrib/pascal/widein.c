int c;
int wfrac()
{

    double f;
    if(c==46){
        c=z95(0);f=0.1;
        while(c>=48&&c<=57){
            wx=wx+f*(double)(c-48);
            f=f/10.0;c=z95(0);
        }
    }
    return 0;
}
int wread()
{
    int neg;
    wx=0.0;
    c=z95(0);
    while(c<=32)c=z95(0);
    neg=c==45;
    if(neg||c==43)c=z95(0);
    while(c>=48&&c<=57){
        wx=wx*10.0+(double)(c-48);
        c=z95(0);
    }
    wfrac();
    if(neg)wx=0.0-wx;
    return 0;
}
