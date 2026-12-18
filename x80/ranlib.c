/* BSD65 ar V7. Le premier membre __.SYMDEF contient des couples
 * nom[14], position de l'en-tête (16 bits little endian). */
#include "archive.h"
#include "obj.h"
#include "replace.h"
#define NEW newPath
#define OLD oldPath
typedef struct {char name[14];u16 at;} Index65;
static Index65 idx[256];
static ArHeader h;
static u8 buf[512];
static u16 src,dest,count;
static u8 rebuild(char *path){
    u16 at=2,start=2,size,n,i,delta,magic,off;
    u32 end,len;
    Exec obj;
    count=0;
    src=vol->find(path);
    if(!siblingPaths(path,".idx")||!src||vol->find(NEW)||vol->find(OLD)||vol->read(src,0,&magic,2)!=2||magic!=AR_MAGIC)return 0;
    end=vol->size(src);if(end>65535UL)return 0;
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
                if(count==256||sym->name[12])return 0;
                strcpy(idx[count].name,sym->name);
                idx[count++].at=at-start;
            }
        }
        at+=26+size+(size&1);
    }
    delta=28+16*count;
    if(end-start+delta>65535UL)return 0;
    for(i=0;i<count;i++)idx[i].at+=delta;
    memset(&h,0,26);strcpy(h.name,"__.SYMDEF");h.mode=0644;h.size[1]=16*count;
    dest=os->save(NEW,&magic,2,0);
    if(!dest)return 0;
    if(vol->write(dest,2,&h,26)!=26||
        (count&&vol->write(dest,28,idx,16*count)!=16*count))goto bad;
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
