/* Supprimer uniquement une table N65 vérifiée sur un exécutable local. */
#include "lib.h"
#include "replace.h"
#define TMP newPath
#define OLD oldPath
static u8 buf[512];
static u8 stripFile(char *name){
    u16 ino=vol->find(name),out,n,at,end,sz;
    Exec h;
    if(!siblingPaths(name,".strip")||!ino||ino>8192||vol->size(ino)>16384||vol->size(ino)<23||
       vol->find(TMP)||vol->find(OLD)||vol->read(ino,0,&h,16)!=16||
       !os->getinode(ino,buf,0)||*(u16*)(buf+2)!=1||!(vol->mode(ino)&0200)||
       h.magic!=0407||(h.entry!=0x8000 && !(h.entry==0x7000&&h.flags==A_CALL))||h.reloc||h.data||h.bss||
       (h.flags!=0&&h.flags!=A_CALL))return 1;
    end=vol->size(ino);
    if(16UL+h.codeSize+h.syms!=end||vol->read(ino,end-6,buf,6)!=6||
       memcmp(buf,"N65!",4)||*(u16*)(buf+4)>1023)return 1;
    sz=6+16*(*(u16*)(buf+4));
    if(end<=16+sz||(h.flags&&sz!=h.syms))return 1;
    end-=sz;h.syms=0;h.codeSize=end-16;
    out=os->save(TMP,&h,16,0);if(!out)return 1;
    for(at=16;at<end;at+=n){
        n=end-at;if(n>512)n=512;
        if(vol->read(ino,at,buf,n)!=n||vol->write(out,at,buf,n)!=n)goto bad;
    }
    if(os->chmodx(out)&&publish(TMP,name,OLD))return 0;
bad:vol->unlink(TMP,0);return 1;
}
int program(int argc,char **argv){
    int i;
    for(i=1;i<argc;i++)if(stripFile(argv[i])){outs("strip: cannot strip ");puts80(argv[i]);return 1;}
    return argc<2;
}
