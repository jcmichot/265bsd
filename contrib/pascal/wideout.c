/* K&R code emitted only for wide scalar programs. Negative accumulation
 * keeps the most negative signed integer printable. */
long wn;
double wx;
int wprint(width)
int width;
{
    int sign,i;
    char digits[12];
    sign=wn<0L;
    if(!sign)wn=0L-wn;
    i=0;
    do{
        digits[i]=48-(int)(wn%10L);
        wn=wn/10L;
        i=i+1;
    }while(wn!=0L);
    if(sign){digits[i]=45;i=i+1;}
    while(width>i){putchar(32);width=width-1;}
    while(i){i=i-1;putchar(digits[i]);}
    return 0;
}
