/* R65B: optional foreground image, memory descriptor, zero-based
 * scheduled image and relocation records, optional MP1 supervisor.
 * h.syms spans the descriptor through the last supervisor byte.
 * h.reloc counts the following aligned MP1 pages. */
static u8 backupImage(u8 op,u8 pages){
    u8 i;
    for(i=0;i<pages;i++)
        if(!io(op,swapStart-INDEXSTART-XBLOCKS-192u-276u-EXEC_BACKUP+i,
               IMAGE+512u*i))return 0;
    return 1;
}
static u8 autoBody(u16 ino,u8 commit){
    Exec h;
    ExecMemory m;
    u16 i,len,base,last=0,at,value;
    u32 start,off,need;
    u8 *p,kind,*buf,n,*dest,saved=0,banked;
    if(!executable(ino,&h) ||
        (h.flags!=(A_AUTO|A_PROC) && h.flags!=(A_AUTO|A_PROC|A_CALL)))return ERROR;
    start=16UL+h.codeSize+h.data;
    if(nodeRead(ino,start,&m,sizeof(m))!=sizeof(m) ||
       memcmp(m.signature,R65_SIGNATURE,4) || !m.text || !m.stackMin || m.zp>64)return ERROR;
    need=(u32)m.text+m.data+m.bss+m.heapMin;
    if(need>32768UL || m.stackMin>2048 || (h.reloc&2047))return ERROR;
    len=m.text+m.data;
    off=sizeof(m)+(u32)len+5UL*m.count;
    if(off+(h.reloc?4096:0)!=h.syms)return ERROR;
    start+=sizeof(m);
    /* Preserve the execve environment at $9b00. Never rely on
     * arithmetic wrapping at the end of the user address space. */
    base=m.count && bankCount>1 && need+m.stackMin+263<=6912 ? 0x8107:0x8000;
    banked=need+m.stackMin>6912;
    if(banked){
        if(!h.reloc)return ERROR;
        start+=off-sizeof(m);
        len=4096;
        base=0x8000;
        m.count=0;
    }
    /* A fresh launch owns MAIN. For exec, prepare small images in
     * scratch, or preserve exactly the pages a larger image may touch.
     * The old image survives a malformed final fixup. */
    dest=(u8*)base;
    if(!commit){
        if(len<=768)dest=(u8*)0xb800;
        else {
            saved=(base-0x8000+len+511)>>9;
            if(!backupImage(2,saved))return ERROR;
        }
    }
    if(nodeRead(ino,start,dest,len)!=len)goto failed;
    if(banked){
        if(memcmp(dest+3,"MP1",3)||memcmp(dest+8,"BR32",4))goto failed;
        *(u16*)(dest+6)=ino;
    }
    off=start+len;
    for(i=0;i<m.count;i++,off+=5){
        /* Batch records in the unused part of the signal target page. */
        if(!(i&15)){
            n=m.count-i>16?80:5*(m.count-i);
            if(nodeRead(ino,off,(void*)0x7150,n)!=n)goto failed;
        }
        buf=(u8*)0x7150+5*(i&15);
        at=*(u16*)buf;
        kind=buf[2];
        if(at<last || at>=len)goto failed;
        last=at+1;
        if(kind==128){
            if(last==m.text || ++last>len)goto failed;
        }else if(kind!=32 && kind!=64)goto failed;
        value=base+*(u16*)(buf+3);
        p=dest+at;
        if(kind==128)*(u16*)p=value;
        else *p=kind==64?value>>8:value;
    }
    if(dest!=(u8*)base)memcpy((void*)base,dest,len);
    if(base!=0x8000){
        IMAGE[0]=0x4c;
        *(u16*)(IMAGE+1)=base;
    }
    RSIZE=base-0x8000+len;
    return 0;
failed:
    if(saved && !backupImage(1,saved)){
        /* The old process must never resume on a partial restore. */
        CALL=60; ARG=137; /* finish after restoring PROC */
    }
    return ERROR;
}
