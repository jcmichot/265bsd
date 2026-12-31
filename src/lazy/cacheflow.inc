/* The regular V7 cache is write-through. Use the same hash and store
 * physical sector keys, never virtual inode numbers. A new window
 * invalidates overlapping old keys before publishing replacement data. */
static u8 stage(u16 sector, u8 *src) {
    u16 block=BASE3+sector;
    u8 line=((u8)block^(u8)(block>>8))&127;
    line|=32;
    if(REG(0xeff6)>=8) {
        u16 *tag=(u16*)0xd8eb+line;
        if(*tag==block) *tag=0;
        if (!transfer(2,sector,src)) return 0;
        if(sector>=272 && !REG(0xf6dd)){
            *tag=0;
            auxblock(2,REG(0x66d4+(line>>5)),0x20+2*(line&31),src);
            *tag=block;
        }
        return 1;
    }
    return transfer(2,sector,src);
}
