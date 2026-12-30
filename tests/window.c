/* Identical workload linked at the two supported direct entry addresses. */
#include "lib.h"
static u8 buffer[512];
static unsigned nested(unsigned depth) {
    volatile u8 frame[24];
    frame[0]=depth;
    frame[23]=depth+7;
    if(depth && !nested(depth-1))return 0;
    return frame[0]==depth && frame[23]==depth+7;
}
int program(int argc,char **argv){
    unsigned i,file;
    unsigned long pos;
    if(argc!=2 || !nested(5))return 1;
    if(argv[1][0]=='d' && *(volatile u8*)0xbfff!=0x5a)return 7;
    file=vol->find(argv[1]);
    if(file)vol->unlink(argv[1],0);
    file=vol->create(argv[1],0);
    if(!file)return 2;
    for(pos=0;pos<2048;pos+=512){
        for(i=0;i<512;i++)buffer[i]=i+(pos>>9);
        if(vol->write(file,pos,buffer,512)!=512)return 3;
    }
    for(pos=0;pos<2048;pos+=512){
        memset(buffer,0,512);
        if(vol->read(file,pos,buffer,512)!=512)return 4;
        for(i=0;i<512;i++)if(buffer[i]!=(u8)(i+(pos>>9)))return 5;
    }
    if(!vol->unlink(argv[1],0))return 6;
    puts80("WINDOW OK");
    return 0;
}
