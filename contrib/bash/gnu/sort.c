/* cc65's assembly qsort calls a raw address. Compile the comparator
 * calls as C instead so the MP1 callback pass can translate them.
 * Heapsort needs no extra buffer or recursive hardware stack frames. */
#include <stdlib.h>
typedef int __fastcall__ (*Compare)(const void *,const void *);

static void exchange(unsigned char *a,unsigned char *b,unsigned n){
    while(n--){
        unsigned char t=*a;
        *a++=*b;
        *b++=t;
    }
}

static void down(unsigned char *a,unsigned count,unsigned i,unsigned size,Compare cmp){
    while(i<count/2){
        unsigned j=2*i+1;
        if(j+1<count && cmp(a+j*size,a+(j+1)*size)<0)j++;
        if(cmp(a+i*size,a+j*size)>=0)break;
        exchange(a+i*size,a+j*size,size);
        i=j;
    }
}

void __fastcall__ qsort(void *base,unsigned count,unsigned size,Compare cmp){
    unsigned char *a=base;
    unsigned i=count/2;
    if(!size)return;
    while(i)down(a,count,--i,size,cmp);
    while(count>1){
        count--;
        exchange(a,a+count*size,size);
        down(a,count,0,size,cmp);
    }
}
