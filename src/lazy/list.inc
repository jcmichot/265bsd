static u8 scan(void) {
    INFO->entries=30;
    return transfer(2,139,INFO);
}
static u8 listOne(char *arg) {
    u8 id=arg[2]-'A', slotId=arg[1]-'A', ok;
    flags=arg[3]-'A';
    if (slotId>=16 || id<2 || id>14 || !MROOT[slotId] || MKIND[slotId]!=KIND) return 1;
    MSLOT=slotId;
    if (!transfer(1,139,INFO)) return 1;
    prefix[0]=0;
    if (id!=2) {
        if (!transfer(1,id+2,SECTOR)) return 1;
        strcpy(prefix,(char*)SECTOR+6);
    }
    showEntry(".",1,0);
    showEntry("..",1,0);
    ok=remoteStart(INFO->spec) && remoteList(prefix);
    remoteStop();
    if (!ok) text("ls: remote directory read failed\n");
    return !ok;
}
