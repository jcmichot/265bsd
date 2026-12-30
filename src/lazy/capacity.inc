/* Mailbox in the invalidated kernel sector buffer. Return raw wire
 * counters so that the network overlays never need 64-bit arithmetic. */
#define CAP_REPLY ((u8*)0x6900)
#define CAP_CLASS REG(0x6930)
#ifdef SMB_LOOKUP
static u8 querySize(u8 kind) {
    u16 off;
    u8 bytes=kind==7 ? 32 : 24;
    request(16,41);                 /* SMB2 QUERY_INFO */
    BODY[2]=2;                     /* SMB2_0_INFO_FILESYSTEM */
    BODY[3]=kind;
    BODY[4]=bytes;
    memcpy(BODY+24,fid,16);
    if (!success(41,9)) return 0;
    off=W(BODY+2);
    if (off<72 || off>length || D(BODY+4)!=bytes || length-off<bytes) return 0;
    memcpy(CAP_REPLY,PDU+off,bytes);
    return kind;
}
#endif
static u8 capacity(void) {
    if (!transfer(1,139,INFO)) return 0;
    if (remoteStart(INFO->spec)) {
#ifdef SMB_LOOKUP
        path="";
        if (openFile(1)) {
            CAP_CLASS=querySize(7); /* FileFsFullSizeInformation */
            if (!CAP_CLASS && status) CAP_CLASS=querySize(3);
            closeFile();
        }
#else
        u8 *p;
        memcpy(N3_FH,n3Root,65);
        n3Begin(18);               /* NFSv3 FSSTAT */
        if (n3RPC(2049,512)) {
            if (n3Get()) n3Take(84);
            p=n3Take(52);          /* six hyper values and invarsec */
            if (!n3Error) {
                memcpy(CAP_REPLY,p,48);
                CAP_CLASS=18;
            }
        }
#endif
    }
    remoteStop();
    return 0;
}
