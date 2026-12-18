
main()
{
    int n;
     n=0;
    if(0 && ++n)n=2;
    if(1 || ++n)n+=3;
    if (n==3)
        puts80("KROK");
    else
        puts80("KRFAIL");
    return 0;
}
