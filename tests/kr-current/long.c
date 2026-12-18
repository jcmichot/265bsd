
main()
{
    long a,b;
     a=70000L;
    b=3L*a+9L;
    if (sizeof(long)==4 && (int)(b/1000L)==210 && (int)(b%1000L)==9)
        puts80("KROK");
    else
        puts80("KRFAIL");
    return 0;
}
