/* Pointer differences use elements in either direction. */
main()
{
    int a[6];
    int *p;
    p = a + 5;
    if (a-p == -5 && p-a == 5)
        puts80("KROK");
    return 0;
}
