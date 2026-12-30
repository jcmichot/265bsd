/* Synchronous display lease. The foreground supervisor serializes calls.
 * Save the hardware state before taking over the Apple II video pages.
 * Reserve both HGR pages as a unit: ROM HGR2 switches without a syscall. */
#define VOWNER REG(0x68fc)
#define VPAGES REG(0x68fd)
#define VSAVED REG(0x68fe)
#define VTEXT 1
#define VHGR 2
#define VHGR2 4
#define VAUX 8
#ifndef VIDEO_QUERY
static u8 acquireVideo(u8 pages){
    if(VOWNER||*os->monitor->tty||*os->destination||*os->capture||*os->input)return 0;
    VOWNER=RTC->consolePid?RTC->consolePid:1;
    VPAGES=pages;
    VSAVED=(REG(0xc018)>>7)|((REG(0xc01a)>>7)<<1)|
        ((REG(0xc01b)>>7)<<2)|((REG(0xc01c)>>7)<<3)|
        ((REG(0xc01d)>>7)<<4)|((REG(0xc01f)>>7)<<5);
    REG(0xc000)=0;REG(0xc00c)=0;REG(0xc054)=0;
    REG(0xc051)=0;REG(0xc052)=0;REG(0xc056)=0;
    return 1;
}
static void releaseVideo(void){
    u8 s=VSAVED;
    REG(0xc050+((s>>1)&1))=0;REG(0xc052+((s>>2)&1))=0;
    REG(0xc054+((s>>3)&1))=0;REG(0xc056+((s>>4)&1))=0;
    REG(0xc00c+(s>>5))=0;REG(0xc000+(s&1))=0;
    VPAGES=0;VOWNER=0;
}
#endif
