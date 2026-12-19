enum flags {off, on, mask=0x40, last};
main()
{
    enum flags test;
    test = last;
    if (test == 65 && off == 0 && on == 1)
        puts80("KROK");
    return 0;
}
