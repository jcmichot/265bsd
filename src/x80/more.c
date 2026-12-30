/* Pager 80x24. Laisser une ligne pour le prompt et ne jamais attendre
 * une touche si la sortie est redirigee vers un fichier ou un tube. */
#include "lib.h"
static u8 buffer[512],lines,interactive;
static u8 nextpage(void){
    u8 c,i;
    outs("--More--");os->refresh();
    for(;;){
        c=os->getkey();
        if(c=='q'||c=='Q'||c==3||c==27||c==' '||c==13||c==10)break;
    }
    for(i=0;i<8;i++)putchar(8);
    lines=(c==13||c==10)?1:REG(0xe064)-2;
    return c==' '||c==13||c==10;
}
static u8 show(u8 c){
    u8 n=1;
    if(!interactive){putchar(c);return 1;}
    if(c==13)return 1;
    if(c==9){n=8-((*os->monitor->tty?REG(0xe065):*os->cursor%80))%8;c=' ';}
    if(c<32&&c!=10)c='?';
    while(n--){
        if(!lines&&!nextpage())return 0;
        putchar(c);
        if(c==10||!((*os->monitor->tty?REG(0xe065):*os->cursor%80)))lines--;
    }
    return 1;
}
int program(int argc,char **argv){
    u16 i,j,n,ino;
    u32 pos,size;
    interactive=1;
    if(*os->capture||*os->destination)interactive=0;
    lines=REG(0xe064)-2;
    if(argc==1){
        if(!*os->input){puts80("usage: more file ...");return 2;}
        /* En redirection le shell fournit un tube matérialisé. */
        for(j=0;j<*os->length;j++){
            if(*os->length<=768||j<256){
                if(!show((*os->input)[j]))break;
            }else{
                n=(j-256)&511;
                if(!n&&!os->block(1,*os->swapBase+
                   (*os->input==(u8*)0xa00?64:159)+((j-256)>>9),buffer))return 1;
                if(!show(buffer[n]))break;
            }
        }
    }
    for(i=1;i<argc;i++){
        ino=vol->find(argv[i]);
        if(!ino||(vol->mode(ino)&0170000)!=REGULAR){
            outs("more: cannot read ");puts80(argv[i]);return 1;
        }
        size=vol->size(ino);
        for(pos=0;pos<size;pos+=n){
            n=vol->read(ino,pos,buffer,size-pos>512?512:(u16)(size-pos));
            if(!n||n>512){puts80("more: read error");return 1;}
            for(j=0;j<n;j++)if(!show(buffer[j]))goto done;
        }
    }
done:
    if(interactive&&(*os->monitor->tty?REG(0xe065):*os->cursor%80))putchar(10);
    return 0;
}
