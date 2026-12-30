/* Volatile mailbox in the invalidated kernel sector buffer. */
#define relativeName ((char*)0x6900)
#define component ((char*)0x6a00)
#define resultId REG(0x69ff)
#define parentId REG(0x6572)
static u8 probeObject(void) {
#ifdef SMB_LOOKUP
    path = relativeName;
    if (!openFile(0)) return 0;
    /* The path component is now part of relativeName. Reuse its scratch
     * for LastWriteTime until netmap constructs the V7 inode. */
    memcpy(component,BODY+24,8);
    SIZE32(0x69f8) = D(BODY+52) ? 0xffffffffUL : D(BODY+48);
    REG(0x69fc) = !!(BODY[56] & 16);
    return closeFile();
#else
    u8 *a;
    if (!n3Resolve(relativeName)) return 0;
    if (!n3Get()) {
        if (n3Error) return 0;
        n3Begin(1);
        if (!n3RPC(2049,512)) return 0;
    }
    a = n3Take(84);
    if (n3Error || (a[3]!=1 && a[3]!=2)) return 0;
    memcpy(component,a+68,4);
    SIZE32(0x69f8) = (n3Word(a+20) || n3Word(a+22)) ? 0xffffffffUL :
        ((u32)n3Word(a+24)<<16) | n3Word(a+26);
    REG(0x69fc) = a[3]==2;
    return 1;
#endif
}
static u8 lookupObject(void) {
    u8 ok;
    if (parentId==2 && !strcmp(component,"..")) {
        resultId=254; /* delegate mount-root traversal to V7 */
        return 0;
    }
    *relativeName = 0;
    if (parentId != 2) {
        if (parentId<3 || parentId>14 || !transfer(1,2+parentId,RECORD) || !RECORD->dir)
            return 0;
        if (!strcmp(component,"..")) {
            resultId=RECORD->parent;
            return 0;
        }
        strcpy(relativeName,RECORD->path);
        strcat(relativeName,"/");
    }
    if (!strcmp(component,".")) {
        resultId=parentId;
        return 0;
    }
    if (strlen(relativeName)+strlen(component)>=248 || !transfer(1,139,INFO)) return 0;
    strcat(relativeName,component);
    ok=remoteStart(INFO->spec) && probeObject();
    remoteStop();
    if (ok) resultId=255;
    return 0;
}
