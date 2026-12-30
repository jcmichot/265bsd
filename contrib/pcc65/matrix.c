typedef char *String;
typedef int (*Action)();
int twice(n)
int n;
{
    return n+n;
}
main()
{
    int a[2][3];
    int i,j;
    String s;
    Action op;
    s="BSD";
    op=twice;
    for(i=0;i<2;i++)
        for(j=0;j<3;j++)
            a[i][j]=10*i+j;
    printf("%d %d %d %c\n",sizeof(a),a[0][2],(*op)(a[1][2]),s[1]);
}
