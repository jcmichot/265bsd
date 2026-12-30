long s,t;
int wscale(p)
int p;
{
    int i;
    s=1L;
    i=0;
    while(i<p){s=s*10L;i=i+1;}

    wn=(long)wx;
    t=(long)((wx-(double)wn)*(double)s+0.5);
    if(t>=s){wn=wn+1L;t=t-s;}
    return 0;
}
int wfloat(fmt)
int fmt;
{
    int p,w,d;
    p=fmt%10;
    w=fmt/10;
    if(wx<0.0){putchar(45);w=w-1;wx=0.0-wx;}
    wscale(p);
    if(p)w=w-p-1;
    wprint(w);
    if(p)putchar(46);
    while(p){
        s=s/10L;
        d=(int)(t/s);
        putchar(48+d);
        t=t%s;
        p=p-1;
    }
    return 0;
}
