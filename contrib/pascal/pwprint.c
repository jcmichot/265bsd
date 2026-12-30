/* Pass the address of the full 32-bit value across object boundaries.
 * The caller owns its scratch variable until this routine returns. */
long pwvalue;
int pwset(src)
char *src;
{
    char *dst;
    dst=(char *)&pwvalue;
    dst[0]=src[0];
    dst[1]=src[1];
    dst[2]=src[2];
    dst[3]=src[3];
    return 0;
}

int pwprint(width)
int width;
{
    int sign,i;
    char digits[12];
    sign=pwvalue<0L;
    if(!sign)pwvalue=0L-pwvalue;
    i=0;
    do{
        digits[i]=48-(int)(pwvalue%10L);
        pwvalue=pwvalue/10L;
        i=i+1;
    }while(pwvalue!=0L);
    if(sign){digits[i]=45;i=i+1;}
    while(width>i){putchar(32);width=width-1;}
    while(i){i=i-1;putchar(digits[i]);}
    return 0;
}
