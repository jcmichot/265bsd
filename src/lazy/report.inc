/* Report the last SMB command, NT status and failed 512-byte page.
 * FFFFFFFF means no valid SMB reply reached the parser. */
#define outputByte ((void (__fastcall__ *)(u8))0x1023)
static void hexByte(u8 n) {
    outputByte("0123456789ABCDEF"[n>>4]);
    outputByte("0123456789ABCDEF"[n&15]);
}
static void reportRead(void) {
    u8 i=4;
    ((void (__fastcall__ *)(char *))0x123a)("SMB ");
    hexByte(commandId);
    outputByte(' ');
    do { hexByte(((u8*)&status)[--i]); } while(i);
    outputByte(' ');
    hexByte(REG(0x664d));
    hexByte(REG(0x664c));
    hexByte((nextPage-208)<<1);
    hexByte(0);
    outputByte(10);
}
