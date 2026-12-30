/* V7 owns "." and "..". Present one 16-byte directory record for
 * each configured device beyond those two physical entries. */
static u16 directoryEntry(u16 dir,u16 off,void *record){
    u8 index;
    char *name=(char*)record+2;
    if(dir!=devDir || off<32)return vol->read(dir,off,record,16);
    if(off>=432)return 0;
    index=(off>>4)-2;
    memset(record,0,16);
    if(index>=2&&index<11&&!diskBlocks[index-1])return 16;
    *(u16*)record=32769u+index;
    if(index>=11){
        u8 slot=1+(index-11)/2;
        if(!(fdMask&(1u<<slot))){*(u16*)record=0;return 16;}
        strcpy(name,"fds1d1");
        name[3]+=(slot-1);
        name[5]+=(index-11)&1;
    }
    else if(!index)strcpy(name,"null");
    else if(index==1)strcpy(name,"console");
    else{
        name[0]='h';name[1]='d';name[2]='0'+index-1;
    }
    return 16;
}
