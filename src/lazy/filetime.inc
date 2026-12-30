/* Divide FILETIME by 10^7 in base 256 after removing the 1601 epoch.
 * The remainder times 256 still fits in an unsigned 32-bit word. */
static void filetime(u8 *p){
    static const u8 epoch[]={0,128,62,213,222,177,157,1};
    u16 n=0;
    u8 i,b[8];
    u32 r=0;
    modified=0;
    for(i=0;i<8;i++){
        n=(u16)p[i]-epoch[i]-(n>>15);b[i]=n;
    }
    if(n&32768)return;
    for(i=8;i;){
        r=(r<<8)|b[--i];
        if(i>=4 && r>=10000000UL)return;
        modified=(modified<<8)|(r/10000000UL);
        r%=10000000UL;
    }
}
