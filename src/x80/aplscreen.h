/* Each gate call transfers an aligned MAIN sector. Preserve neighboring
 * bytes for unaligned starts and short tails. AUX text is already mapped. */
static void screenRead(u16 addr,u8 *dst,u16 n){
    u16 off,take;
    if(JOB->aux){memcpy(dst,(void*)addr,n);return;}
    while(n){
        off=addr&511;
        take=512-off;if(take>n)take=n;
        JOB->move(0x100|(addr>>8&254));
        memcpy(dst,(u8*)0xba00+off,take);
        addr+=take;dst+=take;n-=take;
    }
}
