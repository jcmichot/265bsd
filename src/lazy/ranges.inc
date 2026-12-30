/* Each open file needs only one tag, regardless of its byte count.
 * The reader gets the full window number from the transfer offset. */
static u8 fileNode(u8 id, u32 length) {
    /* Keep the true size in directory listings. Never truncate a read. */
    if(length>33554432UL)return 0;
    U16(node)=0100444;
    U16(node+2)=1;
    U16(node+8)=length>>16;
    U16(node+10)=length;
    node[14]=id+6;
    return 1;
}
