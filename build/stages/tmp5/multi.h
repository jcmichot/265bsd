#ifndef MULTI65
#define MULTI65
/* The LC directory contains only routing information. Long names occupy
 * two private blocks just before the kernel overlays, eight per page. */
#ifdef PRO_APPLE
#define mountPage ((u8*)0xba00)
#else
static u8 mountPage[512];
#endif
static u8 route(u8 drive){
    u8 i;
    for(i=0;i<MCOUNT;i++)if(MROOT[i]&&MDRIVE[i]==drive)return i;
    return MCOUNT;
}
static u8 loadPoint(u8 slot){
    if(!MROOT[slot]||(MDRIVE[slot]!=127&&!os->block(1,*os->swapBase-191+(slot>>3),mountPage)))return 0;
    MSLOT=slot;
    proDrive=MDRIVE[slot];
    *os->proMounted=MKIND[slot]==3?0:MKIND[slot];
    *os->secondEnd=MEND[slot];
    *os->mountIno=MROOT[slot];
    if(proDrive==127)strcpy(os->point,"/tmp");else memcpy(os->point,mountPage+64*(slot&7),46);
    os->point[45]=0;
    return 1;
}
static u8 reservePoint(u8 drive,char *point){
    u8 i;
    if(route(drive)!=MCOUNT)return 0;
    for(i=0;i<MCOUNT&&MROOT[i];i++);
    if(i==MCOUNT){puts80("mount: 16 volumes maximum");return 0;}
    if(!os->block(1,*os->swapBase-191+(i>>3),mountPage))return 0;
    strcpy((char*)mountPage+64*(i&7),point);
    if(!os->block(2,*os->swapBase-191+(i>>3),mountPage))return 0;
    MSLOT=i;
    MBASE[i]=*os->swapBase-INDEXSTART+INDEXSPAN*i;
    proDrive=drive;
    return 1;
}
static void publishPoint(void){
    /* Publish the mount inode last, after all index writes succeeded. */
    u8 i=MSLOT;
    MKIND[i]=*os->proMounted;
    MEND[i]=*os->secondEnd;
    MDRIVE[i]=proDrive;
    MROOT[i]=*os->mountIno;
}
#endif
