/* Protocol 29 file checksum: MD4 of the little-endian seed followed by
 * the complete file. cc65 has little-endian, byte-aligned 32-bit longs.
 * This is a transfer check only, not authentication. */
u32 state4[4],words4[16],seed;
void compress4(void);
static u8 digest[16];
static u8 residue,checkDisk;
static void beginHash(void)
{
    residue=4;
    state4[0]=0x67452301UL; state4[1]=0xefcdab89UL;
    state4[2]=0x98badcfeUL; state4[3]=0x10325476UL;
    words4[0]=seed;
}
static void feedHash(u8 *sector,u16 n)
{
    u8 *block=(u8*)words4;
    u8 fill=residue,part;
    u16 at;
        at=0;
        while(at<n){
            part=64-fill;
            if(n-at<part) part=n-at;
            memcpy(block+fill,sector+at,part);
            fill+=part; at+=part;
            if(fill==64){compress4();fill=0;}
        }
    residue=fill;
}
static u8 endHash(u32 length)
{
    u8 *block=(u8*)words4;
    u8 fill=residue;
    block[fill++]=128;
    memset(block+fill,0,64-fill);
    if(fill>56){compress4();memset(block,0,64);}
    words4[14]=(length+4)<<3;
    words4[15]=(length+4)>>29;
    compress4();
    return memcmp(state4,digest,16)==0;
}

static u8 verifyV7(u16 ino,u32 length,u8 *sector)
{
    u32 offset=0;
    beginHash();
    while(offset<length){
        u16 n=512;
        if(length-offset<512) n=(u16)(length-offset);
        if(vol->read(ino,offset,sector,n)!=n) return 0;
        feedHash(sector,n);
        offset+=n;
    }
    return endHash(length);
}
