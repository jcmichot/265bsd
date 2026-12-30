/* Type metadata belongs to the mounted inode, not the filename. */
static u8 appleType(u16 ino){
    u8 node[64],kind;
    if(ino<16384||ino>=32768u)return 0;
    kind=MKIND[MSERIAL(ino)];
    if(!kind||kind==3)return 0;
    vol->mode(ino);
    *os->drive=128;
    kind=os->getinode(LOCALINO(ino),node,0)?node[51]:0;
    *os->drive=0;
    if(MKIND[MSERIAL(ino)]==4)return kind==2?252:kind==1?250:0;
    return kind;
}
