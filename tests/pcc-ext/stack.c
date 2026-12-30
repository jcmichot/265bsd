rec(n)
int n;
{
    char bytes[2000];
    int data[16];
    bytes[1999]=n;data[15]=n*3;
    if(n)return rec(n-1)+bytes[1999]+data[15];
    return 0;
}
main(){if(rec(3)==24 && rec(3)==24)puts80("KROK");return 0;}
