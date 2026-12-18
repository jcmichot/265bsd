int add(a,b)
int a,b;
{
    return a+b;
}
int apply(fn,a,b)
int (*fn)();
int a,b;
{
    return (*fn)(a,b);
}
main()
{
    int (*fp)();
    fp=add;
    printf("%d %d %d\n",(*fp)(3,4),fp(7,8),apply(add,11,12));
}
