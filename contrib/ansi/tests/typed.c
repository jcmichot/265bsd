/* ANSI-style word parameters, with the original 65C02 ABI. */
int add(int a, int b, int c)
{
    return a+b+c;
}

int main(void)
{
    if(add(12,65,23)==100)
        puts80("KROK");
    else
        puts80("KRFAIL");
    return 0;
}
