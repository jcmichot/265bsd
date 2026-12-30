/* Replace only the ABI boundary. Compare against a plain byte vector. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static char disk[TEXT_PAGES+CLIP_PAGES][512],cache[SLOTS][512];
static char flat[MAXTEXT],saved[MAXTEXT],cutref[MAXCLIP];
static unsigned size,cutsize;
void service(void){
    void *buf=(void*)BOX->address;
    BOX->result=1;
    switch(BOX->op){
    case SPILL:memcpy(disk[BOX->page],buf,512);break;
    case FETCH:memcpy(buf,disk[BOX->page],512);break;
    case CREATE:memset(saved,0,sizeof(saved));break;
    case WRITE:
        assert(BOX->offset+BOX->count<=size);
        memcpy(saved+BOX->offset,buf,BOX->count);break;
    case COMMIT:assert(memcmp(saved,flat,size)==0);break;
    default:abort();
    }
}
static void check(void){
    assert(length==size && gap<=length && point<=length);
    assert(allocated<=TEXT_PAGES+CLIP_PAGES);
    for(unsigned i=0;i<size;i++)assert(get(i)==flat[i]);
    dirty=1;
    save();
    assert(!dirty);
}
int main(int argc,char **argv){
    slots=atoi(argv[1]);
    for(unsigned i=0;i<slots;i++){frames[i]=cache[i];ids[i]=NONE;}
    activeId=NONE;
    srand(36);
    char seed[512];
    for(unsigned i=0;i<MAXTEXT;i+=512){
        for(unsigned j=0;j<512;j++)seed[j]=32+rand()%90;
        insert(seed,512);
        memcpy(flat+i,seed,512);
    }
    size=MAXTEXT;
    insert("!",1);
    check();
    /* A rejected cut must not remove data. */
    cut(5,5+MAXCLIP+1,1);
    check();
    cut(65500,65500+MAXCLIP,1);
    memcpy(cutref,flat+65500,MAXCLIP);
    cutsize=MAXCLIP;
    memmove(flat+65500,flat+65500+MAXCLIP,size-65500-MAXCLIP);
    size-=MAXCLIP;
    check();
    point=65500;yank();
    memmove(flat+65500+MAXCLIP,flat+65500,size-65500);
    memcpy(flat+65500,cutref,MAXCLIP);size+=MAXCLIP;
    check();
    for(unsigned op=0;op<400;op++){
        unsigned p=rand()%(size+1),n=rand()%4096;
        if(n>size-p)n=size-p;
        point=p;
        switch(rand()%5){
        case 0:
            n=1+rand()%512;
            if(size+n>MAXTEXT)break;
            insert(seed,n);
            memmove(flat+p+n,flat+p,size-p);
            memcpy(flat+p,seed,n);size+=n;break;
        case 1:
            removeText(p,n);
            memmove(flat+p,flat+p+n,size-p-n);size-=n;break;
        case 2:
            cut(p+n,p,0);memcpy(cutref,flat+p,n);cutsize=n;break;
        case 3:
            if(size+cutsize>MAXTEXT)break;
            yank();memmove(flat+p+cutsize,flat+p,size-p);
            memcpy(flat+p,cutref,cutsize);size+=cutsize;break;
        default:move(p);
        }
        check();
    }
    printf("cache=%u pages, 400 randomized operations OK, allocation=%u\n",slots,allocated);
    return 0;
}
