/* Screen-only binary I/O. Validate every argument before touching video.
 * Return 1 after loading, or a writer number for the resident dispatcher. */
#include "lib.h"
#include "aplsave.h"
Xapi *os;
static char *path,*prefix;
#include "aplpath.h"

static char *cursor;
static void spaces(void){
    while(*cursor==' ')cursor++;
}
static u8 parseNumber(u16 *out){
    u32 value=0;
    u8 base=10,digit,seen=0;
    spaces();
    if(*cursor=='$'){base=16;cursor++;}
    while(*cursor&&*cursor!=','&&*cursor!=' '){
        digit=*cursor++;
        if(digit>='0'&&digit<='9')digit-='0';
        else{
            digit&=0xdf;
            if(digit<'A'||digit>'F')return 0;
            digit=digit-'A'+10;
        }
        if(digit>=base)return 0;
        value=value*base+digit;
        if(value>65535UL)return 0;
        seen=1;
    }
    spaces();
    *out=(u16)value;
    return seen;
}
static u8 transfer(u16 ino,u16 addr,u16 len){
    u16 pos=0,off,n,frame;
    while(pos<len){
        off=addr&511;
        frame=(addr>>8)&254;
        n=512-off;if(n>len-pos)n=len-pos;
        if(!JOB->aux)JOB->move(0x100|frame);
        if(vol->read(ino,pos,JOB->aux?(u8*)addr:(u8*)0xba00+off,n)!=n)return 0;
        if(!JOB->aux)JOB->move(0x200|frame);
        pos+=n;addr+=n;
    }
    return 1;
}
u8 overlayMain(void){
    u16 a=0,len=0,aux=0,limit,ino,dir,value;
    u8 save=JOB->length,seen=0,key;
    char *arg=JOB->arg,*end,*slash;
    u32 size;
    os=JOB->api;path=JOB->name;prefix=JOB->prefix;
    cursor=strchr(arg,',');
    if(!cursor)return 0;
    end=cursor;
    while(end>arg&&end[-1]==' ')end--;
    if(*arg=='"'&&end>arg+1&&end[-1]=='"'){arg++;end--;}
    if(end==arg)return 0;
    *cursor++=0;*end=0;
    for(;;){
        spaces();key=*cursor++&0xdf;
        if(!key||!parseNumber(&value))return 0;
        if(key=='A'){a=value;key=1;}
        else if(key=='L'){len=value;key=2;}
        else if(key=='B'){aux=value;key=4;}
        else return 0;
        if(seen&key)return 0;
        seen|=key;
        if(!*cursor)break;
        if(*cursor++!=',')return 0;
    }
    if(aux>1||((seen&2)&&!len))return 0;
    if(a>=0x400&&a<0x800)limit=0x800;
    else if(aux)return 0;
    /* High BASIC reserves MAIN below HGR for the world and save slot. */
    else if(JOB->bounds[0]==0x4001 && a==0x800)limit=0x2000;
    else if(a>=0x800&&a<0xc00)limit=0xc00;
    else if(a>=0x2000&&a<0x6000)limit=0x6000;
    else return 0;
    if(!resolve(arg))return 0;
    ino=vol->find(path);
    if(ino&&(isDisk(ino)||!(vol->mode(ino)&REGULAR)))return 0;
    JOB->aux=(u8)aux;
    if(!save){
        if(!ino)return 0;
        size=vol->size(ino);
        if(!(seen&2)){
            if(size>limit-a)return 0;
            len=(u16)size;
        }
        if(size<len)return 0;
    }
    if(!len||len>limit-a)return 0;
    if(!save){
        /* Page 2 starts one byte below the usual BASIC program. */
        if(!aux&&a<JOB->bounds[1]&&a+len>JOB->bounds[0])return 0;
        return transfer(ino,a,len);
    }
    slash=strrchr(path,'/');
    if(!slash||!slash[1]||strlen(slash+1)>14)return 0;
    *slash=0;dir=vol->find(*path?path:"/");*slash='/';
    if(!dir||!(vol->mode(dir)&DIR))return 0;
    JOB->length=len;JOB->address=a;
    JOB->dir=dir;JOB->old=ino;
    if(dir>16384&&dir<32768u){
        key=MKIND[MSERIAL(dir)];
        if(key==2||key==4)return key;
        if(key!=3)return 0;
    }else if(dir>8192)return 0;
    if(ino&&(vol->mode(ino)&0111))return 0;
    return 3;
}
