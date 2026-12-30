typedef unsigned char u8;
extern u8 maxproc;
extern u8 tasks[];
#define publicPid ((volatile u8*)0x037a)
#define PATH ((volatile u8*)0x9f10)
#define REG(a) (*(volatile u8*)(a))
#define ERROR 255
u8 handlerIndex(u8 sig) {
    switch(sig) {
    case 14:return 4;
    case 2:return 0;
    case 15:return 1;
    case 30:return 2;
    case 31:return 3;
    }
    return ERROR;
}
u8 validPath(void){
    u8 i;
    for(i=0;i<48;i++)if(!PATH[i])return 1;
    REG(0xe0f8)++;
    return 0;
}
/* Tester le PID avant de consulter la structure de 39 octets. */
u8 lookupPid(u8 id){
    u8 i;
    for(i=0;i<maxproc;i++)if(publicPid[i]==id && tasks[(unsigned)i*39])return i;
    return ERROR;
}
/* Une image classique reste en place seulement si tous les autres
   emplacements sont libres. standalone vérifie le clavier et le pipeline. */
u8 alone(void){
    u8 i;
    for(i=1;i<maxproc;i++)if(tasks[(unsigned)i*39])return 0;
    return 1;
}
