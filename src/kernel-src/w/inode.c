/* V7. Les appels sans paramètre lisent la trame cc65 via les ponts.
   Aucun temporaire LLVM ne doit survivre à un appel cc65. */
typedef unsigned char u8;
typedef unsigned int u16;
extern u16 hotIno;
extern u8 joinSector;
extern u16 userID(void);
extern u8 checkIno(void), checkBits(void), fetchIno(void);
extern void read64(void), write64(void), invalidateNames(void), markTime(void);
extern u8 isDir(void), syncblk(void);

u8 accessLocal(void){
    if(!userID())return 1;
    if(!checkIno())return 0;
    return checkBits();
}
u8 inode(u8 put){
    if(put){
        hotIno=0;
        if(!fetchIno())return 0;
        if(isDir())invalidateNames();
        markTime();
        write64();
        return joinSector || syncblk();
    }
    if(!fetchIno())return 0;
    read64();
    return 1;
}
