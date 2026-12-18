/* Le balayage des ROM ne touche pas aux commandes des moteurs.
 * Aucun changement du pilote actif lors de cards probe. */
static void scanROMs(void){
    u8 s,masked,bit;
    u16 p;
    romTest=serialROM=clockROM=diskROM=0;
    for(s=1;s<=7;s++){
        if(s==(REG(0x883)>>4))continue;
        bit=1u<<s;
        masked=(s==3 && !(REG(0xc017)&128));
        if(masked)REG(0xc00b)=0;
        p=0xc000u+256*s;
        romTest|=bit;
        if(REG(p)==0xa2 && REG(p+1)==0x20 && REG(p+2)==0xa0 &&
           REG(p+3)==0 && REG(p+4)==0xa2 && REG(p+5)==3 &&
           REG(p+6)==0x86 && REG(p+7)==0x3c) diskROM|=bit;
        if(REG(p+5)==0x38 && REG(p+7)==0x18 && REG(p+11)==1 &&
           REG(p+12)==0x31)serialROM|=bit;
        if(REG(p)==8 && REG(p+1)==0x78 && REG(p+2)==0x28 &&
           REG(p+4)==0x58 && REG(p+6)==0x70 && REG(p+8)==0x38)clockROM|=bit;
        if(masked)REG(0xc00a)=0;
        (void)REG(0xcfff);
    }
}
