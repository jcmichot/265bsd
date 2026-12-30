int main(void)
{
    if(sizeof(32767)!=2 || sizeof(32768)!=4) return 1;
    if(sizeof(65535U)!=2 || sizeof(65536U)!=4) return 2;
    if(sizeof(0x8000)!=2 || sizeof(0x10000)!=4) return 3;
    if(32768/2!=16384 || 32768<0) return 4;
    if(sizeof(1.5f)!=4 || sizeof(1.5)!=8) return 5;
    if(1.5F+2.5f!=4.0f) return 6;
    puts80("KROK");return 0;
}
