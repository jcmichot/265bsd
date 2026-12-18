union u {int x;char b[2];};
main()
{
    union u v;
     v.x=513;
    if (sizeof(v)==2 && v.b[0]==1 && v.b[1]==2)
        puts80("KROK");
    else
        puts80("KRFAIL");
    return 0;
}
