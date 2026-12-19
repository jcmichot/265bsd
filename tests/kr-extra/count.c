/* The two declarations must have independent storage and initializers. */
left()
{
    static int n = 7;
    return ++n;
}
right()
{
    static int n = 15;
    return ++n;
}
main()
{
    if (left() == 8 && right() == 16 && left() == 9)
        puts80("KROK");
    return 0;
}
