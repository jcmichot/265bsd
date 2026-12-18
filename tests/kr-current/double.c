typedef double real;
main()
{
    real x,y;
     x=16777216.0;
    y=x+1.0;
    if (sizeof(double)==8 && (int)(y-x)==1)
        puts80("KROK");
    else
        puts80("KRFAIL");
    return 0;
}
