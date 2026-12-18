next(){static int n;return ++n;}
main()
{
    int a,b;
     a=next();
    b=next();
    if (a==1 && b==2)
        puts80("KROK");
    else
        puts80("KRFAIL");
    return 0;
}
