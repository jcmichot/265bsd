/* Right-align in the same field as the unscaled byte count. */
static void displaySize(u32 bytes,u8 width){
    char digits[12];
    u8 unit=0;
    u16 remainder=0;
    digits[width]=0;
    if(HUMAN){
        while(bytes>=1024){
            remainder=(u16)bytes&1023;
            bytes>>=10;
            unit++;
        }
    }
    if(unit){
        digits[--width]=" KMGT"[unit];
        if(bytes<10){
            digits[--width]='0'+(remainder*10u)/1024u;
            digits[--width]='.';
        }
    }
    do{digits[--width]='0'+bytes%10;bytes/=10;}while(bytes);
    while(width)digits[--width]=' ';
    EMIT(digits);
}
