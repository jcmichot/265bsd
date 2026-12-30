/* Minimal list-directed output for one signed Fortran INTEGER.
 * PCC K&R ABI, use putchar because its historic printf has no %ld.
 * Keep the working value negative so INT32_MIN is representable.
 * This is a small temporary runtime, not the complete historical libI77. */
int fprint(n)
long n;
{
    char digits[11];
    int i,d;
    i=0;
    if(n<0L)putchar(45);
    else n=0L-n;
    do {
        d=(int)(n%10L);
        digits[i]=48-d;
        i=i+1;
        n=n/10L;
    } while(n!=0L);
    while(i){
        i=i-1;
        putchar(digits[i]);
    }
    putchar(10);
    return 0;
}

/* 16-bit entry point avoids the native PCC wide-call ABI entirely. */
int fprint2(n)
int n;
{
    char digits[6];
    int i,d;
    i=0;
    if(n<0)putchar(45);
    else n=0-n;
    do {
        d=n%10;
        digits[i]=48-d;
        i=i+1;
        n=n/10;
    } while(n!=0);
    while(i){i=i-1;putchar(digits[i]);}
    putchar(10);
    return 0;
}
