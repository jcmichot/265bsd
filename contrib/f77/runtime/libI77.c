/* Small list-directed integer output subset of the V7 libI77 contract.
 * No general formatted I/O or file units yet. */
/* Minimal list-directed output for one signed Fortran INTEGER.
 * PCC K&R ABI, use putchar because its historic printf has no %ld.
 * Keep the working value negative so INT32_MIN is representable.
 * This is a small temporary runtime, not the complete historical libI77. */
int fprint(n)
long n;
{
    char digits[11];
    int i,d,neg;
    i=0;neg=n<0L;
    if(!neg)n=0L-n;
    do {
        d=(int)(n%10L);
        digits[i]=48-d;
        i=i+1;
        n=n/10L;
    } while(n!=0L);
    if(!fiopad(i+neg))return 0;
    if(neg)fiochar(45);
    while(i){
        i=i-1;
        fiochar(digits[i]);
    }
    fiochar(10);
    return 0;
}

/* 16-bit entry point avoids the native PCC wide-call ABI entirely. */
int fprint2(n)
int n;
{
    char digits[6];
    int i,d,neg;
    i=0;neg=n<0;
    if(!neg)n=0-n;
    do {
        d=n%10;
        digits[i]=48-d;
        i=i+1;
        n=n/10;
    } while(n!=0);
    if(!fiopad(i+neg))return 0;
    if(neg)fiochar(45);
    while(i){i=i-1;fiochar(digits[i]);}
    fiochar(10);
    return 0;
}

/* Decimal output of a value already scaled to thousandths by generated
 * code. Fixed three digits; not general G format or full real range. */
int fprint3(n)
long n;
{
    long q;
    int r,i,d,neg;
    char digits[11];
    neg=n<0L;
    if(!neg)n=0L-n;
    q=n/1000L;
    r=0-(int)(n%1000L);
    i=0;
    do{
        d=0-(int)(q%10L);
        digits[i]=48+d;
        i=i+1;
        q=q/10L;
    }while(q!=0L);
    if(!fiopad(i+neg+4))return 0;
    if(neg)fiochar(45);
    while(i){i=i-1;fiochar(digits[i]);}
    fiochar(46);
    fiochar(48+r/100);
    fiochar(48+(r/10)%10);
    fiochar(48+r%10);
    fiochar(10);
    return 0;
}
