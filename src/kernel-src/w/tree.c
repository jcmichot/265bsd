/* V7 0.27.34. Les primitives suffixées 6 conservent les conventions
 * cc65 des E/S et isolent les opérations PDP-11 (mots permutés). */
typedef unsigned char u8;
typedef unsigned int u16;
extern u8 candidate6(void),refill6(void),syncsuper(void),syncblk(void);
extern void consume6(void),clear6(void);
extern u16 fresh6,link6;
extern u8 loadParent6(void),grow6,install6(void);
extern u8 empty6(void),hasChildren6(void),scan6(void),releaseRoot6(void);
u16 allocblk(void){
    if(!candidate6() || !refill6()) return 0;
    consume6();
    if(!syncsuper()) return 0;
    clear6();
    return syncblk()?fresh6:0;
}
u16 indirect(void){
    if(!loadParent6()) return 0;
    if(!link6 && grow6){
        link6=allocblk();
        if(!link6 || !install6()) return 0;
    }
    return link6;
}
u8 freeTree(void){
    if(empty6()) return 1;
    if(hasChildren6() && !scan6()) return 0;
    return releaseRoot6();
}
