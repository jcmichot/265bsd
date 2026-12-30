/* Native V7 block volume. No block or inode allocations on the root disk.
 * Physical drives use 1..7, 64..77 or 128. 127 is private to the kernel. */
#define TMPUNIT 127
#define detected REG(0x0886)
#define banksFree (*os->banks)
#ifdef TMPBOOT
#include "driver.h"
#include "policy.h"
static u8 *const pageTmp=(u8*)0xb600;
static void storeTmp(u16 b) {
    u8 logical;
    b+=14;logical=banksFree+b/94;
    os->aux(2,REG(0x66d0+logical),2+2*(b%94),pageTmp);
}
static void tmpBoot(void) {
    u16 total,first,i,count=1;
    u8 *p=pageTmp;
    if(detected<=banksFree||detected>64||detected-banksFree>23)return;
    if(route(TMPUNIT)!=MCOUNT||vol->find("/tmp")!=12||os->ids[*os->suDepth].uid)return;
    total=requested(94u*(detected-banksFree)-14);
    /* One inode per four blocks. Cap the table at 512 records. */
    first=2+total/32;
    if(first>66)first=66;
    memset(p,0,512);
    for(i=3;i<first;i++)storeTmp(i);
    MW(p)=0100000;MW(p+2)=1;
    MW(p+64)=041777;MW(p+66)=2;MW(p+74)=32;MW(p+77)=first;
    storeTmp(2);
    memset(p,0,512);
    MW(p)=MW(p+16)=2;p[2]=p[18]=p[19]='.';
    storeTmp(first);
    /* V7 free list, groups of 50 PDP-11 block numbers. */
    memset(p,0,512);
    for(i=total-1;i>first;i--){
        if(count==50){
            MW(p)=count;storeTmp(i);memset(p,0,202);count=0;
        }
        MW(p+4+4*count)=i;count++;
    }
    memmove(p+8,p+2,200);
    MW(p)=first;MW(p+2)=0;MW(p+4)=total;MW(p+6)=count;
    MW(p+420)=total-first-1;MW(p+422)=(first-2)*8-2;
    memcpy(p+480,"B06!",4);storeTmp(1);
    /* Cache V7 inode sectors in bank zero of the reserved area.
     * Publish no code until every page is installed. */
    for(i=0;i<detected-banksFree;i++)fast[0x200+i]=REG(0x66d0+banksFree+i);
    MW(fast+0x220)=total;
    MW(fast+0x222)=(first-2)*8;
    for(i=0;i<8;i++)os->aux(2,fast[0x200],8+2*i,fast+i*512);
    driver[13]=fast[0x200];
    /* Publish the driver only after its complete copy is resident. */
    memcpy((void*)0x1000,driver,35);
    memcpy((void*)0x6397,driver+35,35);
    memcpy((void*)0x887,driver+70,25);
    memcpy((void*)0x47eb,hook,6);
    /* ioe, transfer and inode entry points in the checked WIP4 kernel. */
    memcpy((void*)0x12cd,verify,7);
    memcpy((void*)0x437c,advance,6);
    MW(0x3fd4)=0x0894;
    memcpy((void*)0x3467,borrow,3);
    memcpy((void*)0x34dd,selectVolume,3);
    for(i=0;i<MCOUNT&&MROOT[i];i++);
    if(i==MCOUNT)return;
    MKIND[i]=3;MEND[i]=total;MDRIVE[i]=TMPUNIT;MBASE[i]=0;
    MROOT[i]=12;
    outs("tmpfs /tmp: ");dec80(total,1);puts80(" RAM blocks");
}
#endif
