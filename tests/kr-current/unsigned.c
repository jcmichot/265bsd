typedef unsigned int word;
main()
{
    word x;
     x=60000;
    if (x/3==20000 && x%7==3 && (x>>1)==30000)
        puts80("KROK");
    else
        puts80("KRFAIL");
    return 0;
}
