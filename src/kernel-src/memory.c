#include "sys.h"
#include "monitor.h"
extern u8 pid,native[],mapped[];
extern Process tasks[];

/* The kernel and process context are private while servicing BRK 70.
 * The caller sees only 16-bit pointers. Heap state follows ordinary
 * process swaps and fork. A fresh exec clears the context page. */
#pragma code-name ("MEMORY")
#pragma rodata-name ("MEMORY")
#define ERRNO WORD(0x9dfc)
/* Reserve the environment page pair on extended exec images. */
#define END (REG(0x9def)==0x9b ? 0x9b00u : 0x9d00u)
#define WORD(p) (*(u16*)(p))
#define OP REG(0x9f04)
#define A WORD(0x9f10)
#define B WORD(0x9f12)
#define C WORD(0x9f14)
#define D WORD(0x9f16)
#define E WORD(0x9f18)
#define RET WORD(0x9f1a)
#define BRK WORD(0x9df0)
#define HEAD WORD(0x9df2)
#define BASE WORD(0x9df4)
#define FLOOR WORD(0x9df6)
#define NEXT(p) WORD(p)
#define SIZE(p) WORD((p)+2)

/* Sorted live blocks. A gap is free by construction and merges with
 * both neighbours when a block is removed. Never follow a bad link. */
static u16 validate(void){
    u16 p=HEAD,tail=BASE;
    if(BASE<0x8000u || BASE>BRK || BRK>END || FLOOR<BASE || FLOOR>BRK)return 0;
    while(p){
        if(p<tail || p>END-9 || SIZE(p)<5 || SIZE(p)>END-p-4)return 0;
        tail=p+4+SIZE(p);
        if(WORD(p+4)!=0x5aa5 || WORD(tail-2)!=0xa55a)return 0;
        p=NEXT(p);
    }
    return tail<=BRK?tail:0;
}
static u16 allocate(u16 n){
    u16 link=0x9df2,p,at=FLOOR;
    if(!n || n>END-0x8004)return 0;
    for(;;){
        at=(at+1)&0xfffe;
        p=WORD(link);
        if(!p)break;
        if(p>=at && p-at>=4+n)break;
        if(p+4+SIZE(p)>at)at=p+4+SIZE(p);
        link=p;
    }
    if(END-at<4+n)return 0;
    NEXT(at)=p;SIZE(at)=n;WORD(link)=at;
    if(at+4+n>BRK)BRK=at+4+n;
    return at+4;
}
/* Only moving realloc reaches this overlay. The resident search has
 * checked the source pointer and added four bytes to the request.
 * Validate the remaining list before changing a single link. */
static void moveAllocation(void){
    u16 link=0x9df2,p,q,tail;
    if(!validate()){REG(0xe0f4)++;REG(0xe0f3)=6;return;}
    while((p=WORD(link))!=0 && p+4!=A)link=p;
    if(!p || B<5 || B>END-0x8004)return;
    q=allocate(B);
    if(!q){ERRNO=12;return;}
    WORD(q)=0x5aa5;
    WORD(q+B-2)=0xa55a;
    memcpy((void*)(q+2),(void*)(A+2),(SIZE(p)<B?SIZE(p):B)-4);
    if(WORD(link)!=p)link=q-4;
    REG(A+2)=REG(A+SIZE(p)-3)=0xdd;
    WORD(link)=NEXT(p);
    tail=validate();
    BRK=tail>FLOOR?tail:FLOOR;
    RET=q+2;
}
#pragma code-name(push,"XMEM")
static void extendedMemory(void);
#pragma code-name(pop)
void memoryBody(void){
    ERRNO=0;
    RET=(OP==4||OP==5||OP>=7)?65535u:0;
    if(!native[pid]||mapped[pid])return;
    if(OP>=6){extendedMemory();return;}
    if(!REG(0xe0f2)){if(OP==3)moveAllocation();return;}
    /* Never execute a partial restore. A failed disk read keeps the
     * reference allocator active and allows the next call to retry. */
    if(REG(0xe0f2) && io(1,swapStart-2,(void*)0xe100)
       && io(1,swapStart-1,(void*)0x7600)){
        memcpy((void*)0xe300,(void*)0x7600,210);
        REG(0xe0f2)=0;
    }

}

/* Only extended operations overwrite the second half of PROC. */
#pragma code-name ("XMEM")
#pragma rodata-name ("XMEM")
/* Global metadata lives in two auxiliary pages (512 bytes each).
 * The byte owner of each 8 KiB extent is a handle, zero denotes free.
 * Sparse writes use one validity bit per 512-byte block. No stale disk
 * or RAM contents are exposed when an extent changes owner. */
typedef struct { u8 owner,high; u16 low; } XFile;
#define FILES ((XFile*)0xb200)
#define MAP ((u8*)0xb300)
/* MAP uses at most 164 entries. Generation tags in its unused tail
 * prevent a released handle from immediately aliasing a new object. */
#define GEN (MAP+176)
#define VALID ((u16*)0xb400)
#define BUFFER ((u8*)0xb600)
#define XCOUNT 63
#define XDISK (XBLOCKS/16)
#define XSTART (swapStart-INDEXSTART-XBLOCKS)

/* Banks 3 and 4 have a free low window. At 64 banks tmpfs also uses
 * $a000 in banks 16..29. Keep all compiler and process areas separate. */
#pragma code-name(push,"GUARD")
static u8 firstUpper(void){return bankCount==64?30:16;}
static u8 ramCount(void){
    u8 n=bankCount<4?0:bankCount==4?1:2;
    if(bankCount>firstUpper())n+=bankCount-firstUpper();
    return n;
}
#pragma code-name(pop)
static u8 pageIO(u8 op,u8 index,u8 page){
    u8 ram=ramCount(),bank,base;
    if(index>=ram){
        if(second)return 0;
        return io(op,XSTART+16u*(index-ram)+page,BUFFER);
    }
    bank=index<2?3+index:firstUpper()+index-2;
    base=index<2?0x20:0xa0;
    auxblock(op,bankmap[bank],base+2*page,BUFFER);
    return 1;
}
static void release(u8 h){
    u8 i;
    for(i=0;i<ramCount()+XDISK;i++)if(MAP[i]==h)MAP[i]=0;
    FILES[h].owner=0;
}
static u16 reserve(void){
    u8 h,i,k,need,owner;
    u16 count;
    if(B>31 || (!A&&!B))return 0;
    count=(B<<3)+(A>>13)+((A&8191)!=0);
    if(count>ramCount()+XDISK)return 0;
    /* Reap dead and replaced address spaces before choosing a handle.
     * fork copies the ordinary heap, but never inherits X handles. */
    h=0;
    for(i=1;i<=XCOUNT;i++){
        owner=FILES[i].owner;
        if(owner){
            k=owner-1;
            if(k>=TASKS || !(native[k]&128) || !tasks[k].state ||
               tasks[k].state==2)release(i);
        }
        if(!h&&!FILES[i].owner)h=i;
    }
    if(!h)return 0;
    need=count;
    for(i=0;i<ramCount()+XDISK;i++){
        /* Leave the swap index and every live X handle unchanged. */
        if(bankCount==64 && maxproc==35 && i>=8 && i<36)continue;
        if(i>=2 && i<ramCount() && firstUpper()+i-2>=contextBanks &&
           leases[1+firstUpper()+i-2-contextBanks])continue;
        if(MAP[i])continue;
        if(i>=ramCount()&&(readOnly||OP==11))break;
        MAP[i]=h;
        VALID[i]=0;
        if(!--need){
            FILES[h].owner=pid+1;
            FILES[h].low=A;
            FILES[h].high=B;
            native[pid]|=128;
            GEN[h]=GEN[h]%127+1;
            return ((u16)GEN[h]<<8)|h;
        }
    }
    release(h);
    return 0;
}
/* Copy only within the application image or the saved live stack.
 * Exclude the twelve bytes saved by BRK, trap and suspend.
 * Subtract from the limit before comparing to avoid 16-bit wrapping. */
static u16 userBuffer(u16 at,u16 length){
    if(at>=0x100 && at<0x200){
        if(at>0x10cu+REG(0x9f01) && length<=0x200-at)return at+0x9d00u;
    }else if(at>=0x8000u && at<=END && length<=END-at)return at;
    ERRNO=14;
    REG(0xe0f8)++;
    return 0;
}
static u16 transfer(u8 h){
    /* xread/xwrite(handle,buffer,count,offsetLow,offsetHigh). */
    u16 lo=D,left=C,at=B,n,mask,offset;
    u8 hi=E,i=0,skip,page;
    if(E>31)return BAD;
    at=userBuffer(at,left);
    if(!at)return BAD;
    hi+=lo+left<lo;
    if(hi>FILES[h].high || (hi==FILES[h].high && lo+left>FILES[h].low))return BAD;
    skip=(E<<3)+(lo>>13);
    page=(lo>>9)&15;
    offset=lo&511;
    while(left){
        while(i<ramCount()+XDISK){
            if(MAP[i]==h){
                if(!skip)break;
                skip--;
            }
            i++;
        }
        if(i>=ramCount()+XDISK)return BAD;
        mask=1u<<page;
        n=512-offset;
        if(n>left)n=left;
        if(VALID[i]&mask){
            if((OP==8||n<512)&&!pageIO(1,i,page))break;
        }else memset(BUFFER,0,512);
        if(OP==8)memcpy((void*)at,BUFFER+offset,n);
        else{
            memcpy(BUFFER+offset,(void*)at,n);
            if(!pageIO(2,i,page))break;
            VALID[i]|=mask;
        }
        left-=n;at+=n;offset=0;
        if(++page==16){page=0;i++;}
    }
    if(left && left==C)return BAD;
    return C-left;
}
static void extendedMemory(void){
    u8 i;
    auxblock(1,0,0x80,FILES);
    if(OP!=7&&OP!=10)auxblock(1,0,0x82,VALID);
    if(OP==6||OP==11){RET=reserve();if(!RET)ERRNO=12;}
    else{
        RET=BAD;
        i=A;
        if(!i || i>XCOUNT || GEN[i]!=(A>>8) ||
           !(native[pid]&128) || FILES[i].owner!=pid+1){
            ERRNO=14;
            REG(0xe0f9)++;
            return;
        }
        A=i;
        if(OP==7){release(A);RET=0;}
        else if(OP==8||OP==9)RET=transfer(A);
        else if(OP==10){
            RET=0;
            for(i=0;i<ramCount();i++)if(MAP[i]==A)RET++;
        }
    }
    if(OP==11||OP==6||OP==7)auxblock(2,0,0x80,FILES);
    if(OP==11||OP==6||OP==9)auxblock(2,0,0x82,VALID);
}
#include "faults.inc"
