
main()
{
    int a[4];
    int *p;
    p=a;
    p[2]=17;
    if (*(p+2)==17 && (p+3)-p==3)
        puts80("KROK");
    else
        puts80("KRFAIL");
    return 0;
}
