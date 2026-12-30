/* Exercise real VFS calls, including a complete round trip over 23 banks. */
#include "lib.h"
#define data ((u8*)0x9800)
#define FULL 1048576UL
#define N 8192
static u16 file;
static u32 filepos;
static u16 k;
static u8 part;
static char path[]="/tmp/test00";

static int check(void){
    if(vol->find("/tmp")<16384)return 1;
    file=vol->create(path,0);
    if(!file || vol->create(path,0))return 2;
    for(filepos=0;filepos<FULL;filepos+=N){
        /* Every page has two unique address bytes and a uniform payload. */
        memset(data,(u8)(filepos>>13),N);
        for(k=0;k<N;k+=256){
            data[k]=(u8)((filepos+k)>>8);
            data[k+1]=(u8)((filepos+k)>>16);
        }
        if(vol->write(file,filepos,data,N)!=N)return 3;
    }
    if(vol->size(file)!=FULL)return 4;
    puts80("FULL 1048576");
    for(filepos=0;filepos<FULL;filepos+=N){
        memset(data,255,N);
        if(vol->read(file,filepos,data,N)!=N)return 5;
        for(k=0;k<N;k+=256){
            if(data[k]!=(u8)((filepos+k)>>8)||data[k+1]!=(u8)((filepos+k)>>16))return 6;
            data[k]=data[k+1]=(u8)(filepos>>13);
        }
        for(k=0;k<N;k++)if(data[k]!=(u8)(filepos>>13))return 7;
    }
    if(vol->read(file,FULL,data,1))return 8;
    if(!vol->truncate(file)||vol->size(file))return 9;
    if(vol->write(file,0,data,1025)!=1025)return 10;
    memset(data,33,513);
    if(vol->write(file,511,data,513)!=513)return 11;
    if(vol->read(file,510,data,516)!=515 || data[0]!=127 || data[514]!=127)return 12;
    for(k=1;k<=513;k++)if(data[k]!=33)return 13;
    if(!vol->unlink(path,0)||vol->find(path))return 14;
    for(part=0;part<40;part++){
        path[9]=48+part/10;path[10]=48+part%10;
        if(!vol->create(path,0))return 15;
    }
    for(part=0;part<40;part++){
        path[9]=48+part/10;path[10]=48+part%10;
        if(!vol->unlink(path,0))return 17;
    }
    return 0;
}
int program(int argc,char **argv){
    int code=check();
    if(code){outs("TMPTEST ERROR ");dec80(code,1);putchar(10);}
    else puts80("TMPTEST PASS");
    return code;
}
