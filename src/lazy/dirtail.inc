/* Called by the VFS only on a directory read. A regular lookup never
 * downloads a directory. Update the length for following read requests. */
static u8 readNames(void) {
    u8 id=REG(0x68f1)-6, page=(id-1)>>3, ok;
    char *relative=(char*)0xba06;
    if (id<2 || id>14 || !transfer(1,139,INFO)) return 0;
    if (id==2) *relative=0;
    else if (!transfer(1,2+id,SECTOR)) return 0;
    flags=0;
    used=0;
    appendName(".",1,0);
    appendName("..",1,0);
    ok=remoteStart(INFO->spec) && remoteList(relative);
    remoteStop();
    if (!ok) return 0;
    memset(RECORD_PAGE+(used&511),0,512-(used&511));
    U16(RECORD_PAGE+(used&511))=65533u;
    if (!transfer(2,208+(used>>9),RECORD_PAGE)) return 0;
    if (!transfer(1,page,SECTOR)) return 0;
    U16(SECTOR+64*((id-1)&7)+10)=used;
    return transfer(2,page,SECTOR);
}
