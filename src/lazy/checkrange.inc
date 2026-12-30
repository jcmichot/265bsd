/* Each open file needs only one tag, regardless of its byte count.
 * The reader gets the full window number from the transfer offset. */
static u8 fileNode(u8 id, u32 length) {
    /* Keep the true size in directory listings. Never truncate a read. */
    if(length>33554432UL){
        /* The overlay cannot use a caller's C library. Use the resident
         * console entry, before the V7 lookup drops the error reason. */
        u16 output=U16(0x65c9),capture=U16(0x65d8);
        U16(0x65c9)=U16(0x65d8)=0;
        REG(0x1e81)=1; /* Reserved X80 gate padding: diagnostic issued. */
        ((void (__fastcall__ *)(char *))0x123a)("File too large (32 MiB limit)\n");
        U16(0x65d8)=capture;
        U16(0x65c9)=output;
        return 0;
    }
    U16(node)=0100444;
    U16(node+2)=1;
    U16(node+8)=length>>16;
    U16(node+10)=length;
    node[14]=id+6;
    return 1;
}
