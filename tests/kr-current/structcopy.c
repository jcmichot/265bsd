struct s {int a,b;};
main()
{
    struct s x,y;
     x.a=1;
    x.b=2;
    y=x;
    if (y.a==1 && y.b==2)
        puts80("KROK");
    else
        puts80("KRFAIL");
    return 0;
}
