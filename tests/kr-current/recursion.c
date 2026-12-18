fact(n) int n; {if(n<2)return 1;return n*fact(n-1);}
main()
{
    
    if (fact(5)==120)
        puts80("KROK");
    else
        puts80("KRFAIL");
    return 0;
}
