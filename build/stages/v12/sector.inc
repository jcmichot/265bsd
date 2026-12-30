/* Gate tail $68b3..b5 lies below savedZP. Only a synchronous cp read
 * requests frames. These are never published as a permanent VFS tag. */
static u8 ramPages;
static u8 stage(u16 sector, u8 *src) {
    u8 frame=(u8)(sector-208);
    if(frame>=8 && frame<ramPages){
        auxblock(2,bankmap[1+(frame>>4)],
            (frame<64?0x40:0xa0)+2*(frame&15),src);
        return 1;
    }
    /* Small indexes leave 19..31 unused, plus four spare sectors. */
    if(sector>=336)sector-=ramPages==1?(sector<349?317:145):120;
    return transfer(2,sector,src);
}
