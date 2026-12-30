/* V7 0.27.34. Contrôle LLVM. Les primitives 16/32 bits et les appels
 * cc65 opèrent sur la trame privée de core5.s sous verrou V7. */
typedef unsigned char byte;
typedef unsigned int word;
extern byte grow5,put5,second,noCache,streaming,readOnly;
extern word hotIno,cached,blk5,slot5,left5;
extern byte locate5(void),allocate5(void),depth5(void),descend5(void);
extern word valid5(void);
word map5(void){
    if (!locate5() && (!grow5 || !allocate5())) return 0;
    while(depth5()) if(!descend5()) return 0;
    return valid5();
}
extern byte load5(void),permission5(byte),range5(void),directory5(void);
extern byte room5(void),prepare5(void),mapping5(void),temporary5(void);
extern byte full5(void),stream5(void),readblk(word),syncblk(void),commit5(void);
extern void invalidateNames(void),clip5(void),page5(byte),copy5(void),advance5(void);
extern word done5;
word transfer5(void){
    done5=0;
    if(!load5() || (!put5 && !permission5(4)) || !range5()) return 0;
    if(put5){
        if(readOnly) return 0;
        if(directory5()) invalidateNames();
        if(!room5() || !permission5(2)) return 0;
    }else clip5();
    while(left5){
        if(!prepare5() || !mapping5() || !temporary5()) break;
        if(slot5){
            if(!put5 || !full5()) page5(1);
        }else if(!second && full5() && !put5 && (left5>=1024 || streaming || noCache)){
            if(!stream5()) break;
            goto advanced;
        }else if(!second && put5 && full5()) cached=blk5;
        else if(!readblk(blk5)) break;
        copy5();
        if(put5){
            if(slot5) page5(2);
            else if(!syncblk()) break;
        }
advanced:
        advance5();
    }
    if(put5 && done5 && !commit5()) return 0;
    return done5;
}
