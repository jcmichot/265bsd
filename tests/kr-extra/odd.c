/* A packed record with an odd byte count must copy the final char. */
struct point {int x; char y;};
main()
{
    struct point a, b;
    a.x = 258;
    a.y = 45;
    b = a;
    a.y = 1;
    if (b.x == 258 && b.y == 45)
        puts80("KROK");
    return 0;
}
