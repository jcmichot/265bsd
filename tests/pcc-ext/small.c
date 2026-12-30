/* Common workload, small enough for the 0.27.9 page-one frame. */
rec(n)
int n;
{
    char bytes[32];
    bytes[31]=n;
    if(n)return rec(n-1)+bytes[31];
    return 0;
}
main()
{
    if(rec(2)==3) puts80("KROK");
    return 0;
}
