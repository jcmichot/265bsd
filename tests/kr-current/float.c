
main()
{
    float x;
     x=1.5;
    if (sizeof(float)==4 && (int)(x*6)==9)
        puts80("KROK");
    else
        puts80("KRFAIL");
    return 0;
}
