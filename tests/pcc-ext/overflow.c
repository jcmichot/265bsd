rec(n) int n;{
    char bytes[4096];
    bytes[4095]=2;
    if(n)return rec(n-1)+bytes[4095];
    return 20;
}
main(){if(rec(2)==4 && rec(1)==22)puts80("KROK");return 0;}
