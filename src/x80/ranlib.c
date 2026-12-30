/* BSD65 ar V7. Le premier membre __.SYMDEF contient des couples
 * nom[14], position de l'en-tête (16 bits little endian). */
#include "archive.h"
#include "obj.h"
#include "replace.h"
#define NEW newPath
#define OLD oldPath
typedef struct {char name[14];u16 at;} Index65;
/* Reuse the copy window. The measuring pass establishes all member
 * offsets before the publishing pass emits the index in 512-byte chunks. */
#define idx ((Index65*)buf)
static ArHeader h;
static u8 buf[512];
static u16 src,dest,count;
static u16 start,delta;
static u32 end;

static u8 scan(void){
    u16 at=2,size,n,i,slot;
    u32 len;
    Exec obj;
    start=2;count=0;
    while(at<end){
        if(vol->read(src,at,&h,26)!=26)return 0;
        len=long7(h.size);
        if(len>end||at+26UL+len+(len&1)>end)return 0;
        size=len;
        if(at==2&&!memcmp(h.name,"__.SYMDEF",10))start=28+size+(size&1);
        else{
            if(size<22||vol->read(src,at+26,&obj,16)!=16||obj.magic!=0407||
               !(obj.flags&OBJ65)||obj.syms<6||obj.syms>65526u||(obj.syms-6)%16||
               16UL+obj.codeSize+obj.data+obj.reloc+obj.syms!=size)return 0;
            n=(obj.syms-6)/16;
            for(i=0;i<n;i++){
                Name65 *sym=names65+(i&31);
                if(!(i&31)){
                    u16 bytes=(n-i>32?32:n-i)*16;
                    if(vol->read(src,at+26+size-obj.syms+i*16,names65,bytes)!=bytes)
                        return 0;
                }
                if(sym->type!='T')continue;
                if(sym->name[12])return 0;
                if(!dest){count++;continue;}
                slot=count&31;
                memset(idx+slot,0,16);
                strcpy(idx[slot].name,sym->name);
                idx[slot].at=at-start+delta;
                count++;
                if(slot==31&&vol->write(dest,28+(count-32)*16,buf,512)!=512)
                    return 0;
            }
        }
        at+=26+size+(size&1);
    }
    n=(count&31)*16;
    return !dest||!n||vol->write(dest,28+count*16-n,buf,n)==n;
}

static u8 rebuild(char *path){
    u16 magic,off,n,expected;
    dest=0;
    src=vol->find(path);
    if(!siblingPaths(path,".idx")||!src||vol->find(NEW)||vol->find(OLD)||vol->read(src,0,&magic,2)!=2||magic!=AR_MAGIC)return 0;
    end=vol->size(src);if(end>65535UL)return 0;
    if(!scan())return 0;
    expected=count;
    delta=28+16*count;
    if(end-start+delta>65535UL)return 0;

    memset(&h,0,26);strcpy(h.name,"__.SYMDEF");h.mode=0644;h.size[1]=16*count;
    dest=os->save(NEW,&magic,2,0);
    if(!dest)return 0;
    if(vol->write(dest,2,&h,26)!=26||
        !scan()||count!=expected)goto bad;
    off=delta;
    while(start<end){
        n=end-start;if(n>512)n=512;
        if(vol->read(src,start,buf,n)!=n||vol->write(dest,off,buf,n)!=n)goto bad;
        start+=n;off+=n;
    }
    if(publish(NEW,path,OLD))return 1;
bad:vol->unlink(NEW,0);return 0;
}
int program(int argc,char **argv){
    int i;
    for(i=1;i<argc;i++)if(!rebuild(argv[i])){puts80("ranlib: invalid archive or write failure");return 1;}
    return argc<2;
}
