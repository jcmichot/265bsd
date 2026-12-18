struct s {unsigned a:3,b:9,c:4;};
main()
{
    struct s v;
     v.a=5;
    v.b=400;
    v.c=14;
    v.a++;
    if (v.a==6 && v.b==400 && v.c==14)
        puts80("KROK");
    else
        puts80("KRFAIL");
    return 0;
}
