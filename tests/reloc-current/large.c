/* Identical work for direct launch and exec. This checks both ends of
 * an 8 KiB BSS array that cannot fit in a classic BRK window. */
typedef unsigned char u8;
static volatile u8 large[8192];
static const char message[]="BRK32 OK\n";
extern u8 putfd(void);
int entry(void){
    u8 i;
    if(large[0] || large[8191])return 4;
    large[0]=42;
    large[8191]=17;
    if(large[0]!=42 || large[8191]!=17)return 5;
    for(i=0;i<9;i++)((char*)0x9f80)[i]=message[i];
    *(u8*)0x9f04=1;
    *(u8*)0x9f05=9;
    putfd();
    return 0;
}
