/* Le numéro est décodé avant chaque feuille. Aucun appel vers le
   noyau C n'est autorisé sur la pile du processus interrompu. */
typedef unsigned char u8;
extern u8 maxproc,pid,owners[],tasks[],identities[],suDepth;
#define REG(a) (*(volatile u8 *)(a))
extern void slow(u8 op);
#define FALLBACK(n) do { slow(n); __builtin_unreachable(); } while(0)
u8 quickPid(void){return ((volatile u8*)0x037a)[pid];}
u8 quickLimit(void){return maxproc;}
u8 quickParent(void){
    if(pid || tasks[1]) FALLBACK(66);
    return REG(0x03cd);
}
u8 quickClose(void){
    if(REG(0x9f04)<8) FALLBACK(6);
    return 255;
}
u8 quickUid(void){
    if(pid>=32) FALLBACK(24);
    u8 i=pid<<3;
    REG(0x9f80)=owners[i];
    REG(0x9f81)=owners[i+1];
    REG(0x9f04)=owners[i+5];
    return owners[i+4];
}
u8 quickGid(void){
    if(suDepth || pid>=32) FALLBACK(47);
    /* Fixed eight-byte ABI field, avoid loop overhead on every getgid. */
    #pragma clang loop unroll(full)
    for(signed char j=7;j>=0;j--)((volatile u8*)0x9f82)[j]=identities[36+j];
    u8 i=pid<<3;
    REG(0x9f80)=owners[i+2];
    REG(0x9f81)=owners[i+3];
    REG(0x9f04)=owners[i+7];
    return owners[i+6];
}
