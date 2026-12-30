/* One logical name may span several V7-sized records. A short read
 * or a damaged continuation must never become a truncated pathname. */
static u8 nextName(u16 dir,u16 *offset,char *name) {
    u8 fragment[16];
    u16 bytes=0, type;
    do {
        if (*offset>65504u || vol->read(dir,*offset,fragment,16)!=16) return 0;
        *offset+=16;
        type=*(u16*)fragment;
        if ((type!=65534u && type!=65535u) || bytes>252) return 0;
        memcpy(name+bytes,fragment+2,14);
        bytes+=14;
    } while (type==65535u);
    name[bytes]=0;
    return 1;
}
static u8 networkDir(u16 dir) {
    return dir>16384 && dir<32768u && MKIND[MSERIAL(dir)]>=5;
}
