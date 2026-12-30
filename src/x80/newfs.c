/* V7 PDP-11 de données. Le superbloc valide est publié en dernier. */
#include "lib.h"
#define WRITER65
#include "media.h"
#include "multi.h"
static u8 sb[512],page[512],drive;
static u16 total,first;
static void directory(u8 *p,u16 self){
    MW(p)=self;p[2]='.';MW(p+16)=2;p[18]=p[19]='.';
}
static void folder(u8 *p,u16 links,u16 bytes,u16 block){
    MW(p)=040755;MW(p+2)=links;MW(p+10)=bytes;MW(p+13)=block;
}
static u8 format65(void){
    u16 i,count=1;
    /* Invalider l'ancien superbloc avant de toucher aux inodes. */
    if(!mediaWrite(drive,1,page)||!mediaWrite(drive,0,page))return 0;
    for(i=3;i<first;i++)if(!mediaWrite(drive,i,page))return 0;
    MW(page)=0100000;MW(page+2)=1;
    folder(page+64,3,48,first);folder(page+128,2,32,first+1);
    if(!mediaWrite(drive,2,page))return 0;
    memset(page,0,512);directory(page,2);MW(page+32)=3;strcpy((char*)page+34,"lost+found");
    if(!mediaWrite(drive,first,page))return 0;
    memset(page,0,512);directory(page,3);
    if(!mediaWrite(drive,first+1,page))return 0;
    memset(page,0,512);
    for(i=total-1;i>=first+2;i--){
        if(count==50){
            MW(page)=count;
            if(!mediaWrite(drive,i,page))return 0;
            memset(page,0,202);count=0;
        }
        MW(page+4+4*count)=i;count++;
    }
    MW(sb)=first;MW(sb+4)=total;MW(sb+6)=count;
    memcpy(sb+8,page+2,200);
    MW(sb+420)=total-first-2;MW(sb+422)=(first-2)*8-3;
    memcpy(sb+480,"B06!",4);
    return mediaWrite(drive,1,sb);
}
int program(int argc,char **argv){
    u8 confirm=argc==3&&!strcmp(argv[1],"-F");
    if(argc!=2&&!confirm){puts80("usage: newfs [-F] /dev/hdN|/dev/fdsNdN");return 2;}
    drive=selector(vol->find(argv[argc-1]));
    if(!mediaRW(drive)||route(drive)!=MCOUNT||os->busy()){
        puts80("newfs: root, busy, absent or unsupported device");return 1;
    }
    total=capacity65(drive);
    if(total<16||!mediaRead(drive,total-1,page))return 1;
    memset(page,0,512);
    first=3+(total-1)/64;
    /* Ten bits per secondary inode, rounded down to a full block. */
    if(first>129)first=129;
    outs("V7 blocks ");dec80(total,1);outs(" inodes ");dec80((first-2)*8,1);putchar(10);
    if(!confirm){puts80("preview only; -F erases this volume");return 0;}
    if(!format65()){puts80("newfs: write or verification error");return 1;}
    puts80("NEWFS OK");return 0;
}
