    /* Leave room for a padded SMB2 DataOffset. A failed transfer must
     * never publish a partially filled cache window. Recover once with
     * a new session and requests small enough for a single TCP segment. */
    readLimit=1024;
    for (;;) {
        nextPage=208;
        used=0;
        strcpy((char*)BUFFER,RECORD->path);
        ok=remoteStart(INFO->spec) && remoteReadRange((char*)BUFFER,start,amount);
        remoteStop();
        if (ok || REG(0xc000)==0x83 || readLimit==512) break;
        /* Login splits spec in place. RX also overlaps the on-disk
         * record scratch area, so restore both before reconnecting. */
        if (!transfer(1,139,INFO) || !transfer(1,id==30?4:2+id,RECORD))return 0;
        readLimit=512;
    }
