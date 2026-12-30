/* Each instance lives in a private AUX bank. The ordered live list lets
 * free holes coalesce without a separate free list. The upper endpoint
 * is exclusive and is also the first byte of the interrupt bridge. */
#include <stdlib.h>
#include <string.h>
typedef struct Block Block;
struct Block { Block *next; unsigned size, guard; };
static Block *head;
static unsigned floor;
unsigned top;  /* Upper limit copied by the fork bridge. */
extern unsigned heapbase(void);
extern void __fastcall__ leave(unsigned char status);
#define LIMIT 0x8800u
#define COST (sizeof(Block)+2)
#define PAYLOAD(b) ((unsigned char*)((b)+1))

static void check(Block *b){
    unsigned pos=(unsigned)b;
    if(pos<floor || pos>LIMIT-COST || b->guard!=0xa55a ||
       b->size>LIMIT-pos-COST || (b->next && ((unsigned)b->next<pos+COST+b->size ||
       (unsigned)b->next>LIMIT-COST)) || PAYLOAD(b)[b->size]!=0x5a ||
       PAYLOAD(b)[b->size+1]!=0xa5)leave(134);
}
static void init(void){
    if(!top)floor=top=heapbase();
}
int brk(void *p){
    init();
    /* Keep manual reservations below the allocator, never inside a block. */
    if(head || (unsigned)p>LIMIT || (unsigned)p<heapbase())return -1;
    floor=top=(unsigned)p;
    return 0;
}
void *sbrk(int delta){
    unsigned old;
    init();
    old=top;
    if(delta && (head || (delta<0 ? 0u-(unsigned)delta>old-heapbase()
                                  : (unsigned)delta>LIMIT-old)))return (void*)-1;
    if(delta)floor=top=old+delta;
    return (void*)old;
}
void * __fastcall__ malloc(size_t n){
    Block **link=&head,*b;
    unsigned pos,end;
    if(!n || n>32768u-COST)return NULL;
    init();
    pos=floor;
    for(;;){
        b=*link;
        if(b)check(b);
        end=b?(unsigned)b:LIMIT;
        if(end-pos>=n+COST)break;
        if(!b)return NULL;
        pos=(unsigned)b+COST+b->size;
        link=&b->next;
    }
    b=(Block*)pos;
    b->next=*link;
    b->size=n;
    b->guard=0xa55a;
    PAYLOAD(b)[n]=0x5a;
    PAYLOAD(b)[n+1]=0xa5;
    *link=b;
    if(pos+n+COST>top)top=pos+n+COST;
    return b+1;
}
void __fastcall__ free(void *p){
    Block **link=&head,*b;
    unsigned last=floor;
    if(!p)return;
    while((b=*link)!=NULL){
        check(b);
        if(b+1==p){
            PAYLOAD(b)[0]=PAYLOAD(b)[b->size-1]=0xdd;
            *link=b->next;
            if(!*link)top=last;
            return;
        }
        last=(unsigned)b+COST+b->size;
        link=&b->next;
    }
    leave(134);
}
void * __fastcall__ calloc(size_t count,size_t size){
    void *p;
    if(!count || size>32760u/count)return NULL;
    p=malloc(count*size);
    return p?memset(p,0,count*size):NULL;
}
void * __fastcall__ realloc(void *p,size_t n){
    Block *b;
    void *q;
    if(!p)return malloc(n);
    if(!n){free(p);return NULL;}
    for(b=head;b;b=b->next){
        check(b);
        if(b+1==p)break;
    }
    if(!b)leave(134);
    if(n<=b->size)return p;
    q=malloc(n);
    if(q){memcpy(q,p,b->size);free(p);}
    return q;
}
