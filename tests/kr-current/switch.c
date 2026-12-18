
main()
{
    int n;
     n=3;
    switch(n){case 3:n++;
    case 4:n++;
    break;
    default:n=0;
    }
    if (n==5)
        puts80("KROK");
    else
        puts80("KRFAIL");
    return 0;
}
