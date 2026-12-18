
main()
{
    int a[2][3];
    a[1][2]=42;
    if (a[1][2]==42 && sizeof(a)==12)
        puts80("KROK");
    else
        puts80("KRFAIL");
    return 0;
}
