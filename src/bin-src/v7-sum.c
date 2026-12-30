/* UNIX V7 sum, contrib/v7/sum.c, LICENSE-Caldera.txt.
 * BRK par tranches de 128 octets, blocs comptables de 512 octets. */
#include "io.h"
#define PROGRAM_NAME "sum"
#include "argv.h"
extern void closefd(void);
static void padded(u32 value,u8 width,char fill){
    char digits[12];
    u8 len;
    ultoa(value,digits,10);
    len=strlen(digits);
    while(len++<width)emit(fill);
    text(digits);
}
static int program(int argc,char **argv){
    int i=1;
    do{
        u8 fd=i<argc && strcmp(argv[i],"-")?openfile(argv[i],0):0;
        u8 n,j;
        u16 sum=0;
        u32 nbytes=0;
        while((n=readbuf(fd))!=0){
            nbytes+=n;
            for(j=0;j<n;j++){
                if(sum&1)sum=(sum>>1)+0x8000;
                else sum>>=1;
                sum+=(u8)BUF[j];
            }
        }
        if(fd){FD=fd;closefd();}
        padded(sum,5,'0');
        padded((nbytes+511)/512,6,' ');
        if(argc>2){emit(' ');text(argv[i]);}
        emit(10);
    }while(++i<argc);
    return 0;
}
