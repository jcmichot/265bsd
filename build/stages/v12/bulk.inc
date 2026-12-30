void __fastcall__ storeBand(u16 bankPage);
/* A short reply or a nonstandard SMB data offset uses the sector path. */
static u8 storeAligned(u8 *data,u16 n){
    u8 frame=(u8)(nextPage-208);
    if(ramPages!=128 || used || n!=4096 || data!=(u8*)0xaf00 ||
       nextPage<216 || nextPage>328 || (frame&7))return 0;
    storeBand(((u16)bankmap[1+(frame>>4)]<<8) |
              ((frame<64?0x40:0xa0)+2*(frame&15)));
    nextPage+=8;
    return 1;
}
