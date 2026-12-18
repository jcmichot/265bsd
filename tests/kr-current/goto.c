
main()
{
    int n;
    n=0;
    again: n++;
    if(n<4)goto again;
    if (n==4)
        puts80("KROK");
    else
        puts80("KRFAIL");
    return 0;
}
