/* Le pont MAME connaît uniquement des numéros d'unité et des blocs de 512.
 * Aucun chemin fourni par la machine invitée ne sort de la machine. */
#define MW(p) (*(u16*)(p))
static u8 selector(u16 dev){
    if(dev>=fdFirst&&isDisk(dev))return fdSelect(dev);
    if(dev==32772u)return 128;
    if(dev>32772u&&dev<fdFirst)return dev-32772u;
    return 0;
}
static u16 capacity65(u8 drive){
    if(!drive)return 0;
    if(drive>=64&&drive<78)return 280;
    return diskBlocks[drive==128?2:drive+2];
}
static u8 mediaRW(u8 drive){
    if(!drive||memcmp((void*)0x8a0,"BSD6",4))return 0;
    if(drive>=64&&drive<78){
        if(REG(0x2c8+drive-64)!=254)return 0;
    }else if(drive!=128&&drive>7)return 0;
    /* Ask the bridge whether the host file actually opened read/write. */
    REG(0x42)=7;
    REG(0x43)=drive>=64&&drive<78?drive:REG(0x883)|drive;
    *(volatile u16*)0x44=0x7600;
    *(volatile u16*)0x46=0;
    REG(0x2fe)=255;REG(0x2ff)=0xb6;
    return !REG(0x2fe);
}
static u8 mediaRead(u8 drive,u16 b,u8 *buf){
    u8 ok;
    *os->drive=drive;ok=os->block(1,b,buf);*os->drive=0;
    return ok;
}
#ifdef WRITER65
#ifdef PRO_APPLE
/* Data assembly and media verification never overlap. */
#define check65 ((u8*)0xba00)
#else
static u8 check65[512];
#endif
static u8 mediaWrite(u8 drive,u16 b,u8 *buf){
    if(!mediaRW(drive)||b>=capacity65(drive))return 0;
    REG(0x42)=2;
    REG(0x43)=drive>=64&&drive<78?drive:REG(0x883)|drive;
    *(volatile u16*)0x44=(u16)buf;
    *(volatile u16*)0x46=b;
    REG(0x2fe)=255;REG(0x2ff)=0xb6;
    return !REG(0x2fe)&&mediaRead(drive,b,check65)&&!memcmp(buf,check65,512);
}
#endif
