int pnumber(n)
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
    return 0;
}

int pwrite(n,t)
int n,t;
{
    if(t==1)return pnumber(n);
    if(t==3)return putchar(n);
    if(n){
        putchar(84);putchar(82);putchar(85);putchar(69);
    }else{
        putchar(70);putchar(65);putchar(76);putchar(83);putchar(69);
    }
    return 0;
}
