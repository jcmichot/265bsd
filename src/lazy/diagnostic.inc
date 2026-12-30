/* The shell's legacy redirection applies to both console descriptors.
 * Temporarily detach it for this diagnostic, as X80 dd does. */
static void emitError(const char *s){
    volatile u16 *destination=(volatile u16*)0x65c9;
    volatile u16 *capture=(volatile u16*)0x65d8;
    u16 saved=*destination,buffer=*capture;
    u8 n;
    *destination=0;
    *capture=0;
    while(*s){
        n=0;
        while(*s && n<128)BUF[n++]=*s++;
        FD=2;COUNT=n;
        if(putfd()!=n)break;
    }
    *capture=buffer;
    *destination=saved;
}
static void error(const char *s){
    emitError(s);
    emitError("\n");
    leave(2);
}
