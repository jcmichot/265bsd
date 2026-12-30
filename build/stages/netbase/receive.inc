    /* Only wget owns the upper 2 KiB. Preserve any bytes after HTTP headers. */
    u8 *buffer=(u8 *)0xb800;
    u16 used=0, t=POLLS, n;
    u32 pos=0;
    if(socket==CTRL && avail>off) {
        used=avail-off;
        memcpy(buffer,CHUNK+off,used);
        off=avail;
    }
    for(;;) {
        n=recvbuf(socket,buffer+used,2048-used);
        if(n) {
            used+=n;
            t=POLLS;
            if(pos+used>expected)return 0;
            if(used<2048)continue;
        } else {
            if(rd(socket+3)!=0x1c) {
                if(!rd(socket+3)||!--t)return 0;
                continue;
            }
            if(stable(socket+38))continue;
            if(pos+used>expected)return 0;
        }
        if(used && fs->write(ino,pos,buffer,used)!=used)return 0;
        pos+=used;
        used=0;
        if(!n)return expected==UNKNOWN||pos==expected;
    }
}

