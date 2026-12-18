twice(n) int n; {return 2*n;}
main()
{
    int (*p)();
    p=twice;
    if ((*p)(21)==42)
        puts80("KROK");
    else
        puts80("KRFAIL");
    return 0;
}
