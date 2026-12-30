/* AUX addresses stay dense. Only the on-disk stream is compacted.
 * The first page always holds startup code. A 2 KiB page can be omitted
 * only after every byte, including split relocations, is known to be zero.
 * The supervisor clears omitted regions before entering the program. */
static u8 zeroBlock[BLOCK],destPage[16],stored,logicalBlock;

/* A -V argument contributes one independent 8 KiB window at $a000.
 * The resident stream remains sparse, each overlay is exactly four MP1
 * chunks, and the 32-bit file cursor also supports images over 64 KiB. */
#include "ldpage.h"
static u32 ovOffset;

static void sendOverlay(void *data){
    if(vol->write(outputIno,ovOffset,data,BLOCK)!=BLOCK)die("overlay write");
    ovOffset+=BLOCK;
}

static void emitBlock(void){
    u8 page,pending;
    if(ovOffset){
        sendOverlay(window);
        return;
    }
    page=8+((logicalBlock>>2)<<3);
    pending=logicalBlock++ & 3;
    if(destPage[stored-1]!=page){
        /* Defer the zero prefix of a page until its first nonzero block.
         * If no such block arrives, that entire page costs no disk I/O. */
        if(!window[0]&&!memcmp(window,zeroBlock,BLOCK))return;
        destPage[stored++]=page;
        while(pending--)send(zeroBlock,BLOCK);
    }
    send(window,BLOCK);
}

/* Preserve the logical end for heapbase. Patch the physical page count
 * and destination table together, before making the file executable. */
static void finish32(Exec *h){
    u16 bytes=(u16)stored<<11;
    u32 payload=bytes+8192UL*ovCount;
    while(offset<4112u+bytes)send(zeroBlock,BLOCK);
    finishPages();
    if(!ovCount&&bytes==h->reloc)return;
    fetch(outputIno,0,window,16+21+16);
    W(window+8)=payload>>16;
    W(window+12)=payload;
    window[16+20]=stored;
    memcpy(window+16+21,destPage,16);
    offset=0;
    send(window,16+21+16);
    ovOffset=4112UL+bytes;
}

static void template32(u16 ino,u16 bytes,u16 end,u16 main){
    u16 at,i;
    for(at=0;at<bytes;at+=BLOCK){
        fetch(ino,at,window,BLOCK);
        if(!at){
            if(main){
                W(window+3)=end;
                W(window+26)=main;
            }else{
                if(memcmp(window+21,"MAP1",4))die("need MAP1 supervisor");
                window[20]=end>>11;
                if(ovCount)window[37]=ovCount;
                for(i=0;i<16;i++)window[21+i]=i<window[20]?8+i*8:0;
            }
        }
        send(window,BLOCK);
    }
}
static void flushBlocks(void){
    if(filled){
        memset(window+filled,0,BLOCK-filled);
        complete();
    }
    drain();
}

int program(int argc,char **argv){
    static char *dest;
    static u16 reserve;
    u16 i,j,base,prefix,entry,super,total;
    Exec h;
    dest="a.out";
    begin65();
    if(setjmp(jump)){
        endUnits();
        if(created)vol->unlink(created,0);
        if(cleanup)vol->unlink("/tmp/.pcc.o",0);
        return 1;
    }
    beginUnits();
    for(i=1;i<argc;i++){
        char *a=argv[i];
        if(EQ(a,"-o")&&i+1<argc)dest=argv[++i];
        else if(EQ(a,"-P")&&argc>=7&&EQ(argv[5],"/tmp/.pcc.o"))cleanup=1;
        else if(EQ(a,"-V")&&i+1<argc)addOverlay(argv[++i]);
        else if(EQ(a,"-s")||EQ(a,"-32")||EQ(a,"/lib/crt0.o"))continue;
        else if((EQ(a,"-H")||EQ(a,"-S"))&&i+1<argc){
            u32 n=0;
            char *p=argv[++i];
            if(!*p)die("missing budget");
            while(*p){
                if(*p<'0'||*p>'9')die("size");
                n=10*n+(*p++-'0');
                if(n>32768UL)die("budget");
            }
            if(a[1]=='H')reserve=n;
            else if(!n||n>2048)die("stack");
        }else if(EQ(a,"-lc")||EQ(a,"/lib/libc.a"))input("/lib/libc32.a");
        else if(*a=='-')die("BRK32 option");
        else input(a);
    }
    if(!nu||useC||vol->find(dest))die("need PCC objects and new output");
    if(ovCount){
        j=lookup("_overlay");
        if(j<ng&&GLOBAL(j)->type=='U'){
            Name65 *api=entry65(j,1);
            api->type='A';
            api->value=0x081f;
        }
    }
    for(i=0;i<ng;i++)if(GLOBAL(i)->type=='U')die(GLOBAL(i)->name);
    prefix=vol->find(lookup("_malloc")!=ng||lookup("_free")!=ng||
        lookup("_calloc")!=ng||lookup("_realloc")!=ng||lookup("_sbrk")!=ng||
        lookup("_brk")!=ng?"/lib/pccheap":"/lib/pccboot");
    super=vol->find(ovCount?"/lib/pccovsuper":"/lib/pccsuper");
    if(!prefix||!super||vol->size(super)!=4096||!vol->size(prefix)||
       vol->size(prefix)>4096||(vol->size(prefix)&511))die("BRK32 runtime");
    base=vol->size(prefix);
    if((u32)base+length+reserve>32768UL)die("BRK32 arena full");
    total=base+length;
    for(i=0;i<ovCount;i++)rebaseOverlay(unitAt(ovUnit[i]),0x9800u-base);
    j=lookup("_main");
    if(j==ng||GLOBAL(j)->type!='T')die("main");
    entry=GLOBAL(j)->value;
    if(entry>=length)die("resident main required");
    for(i=0;i<nu;i++)if(entry>=unitAt(i)->base&&
        entry<unitAt(i)->base+unitAt(i)->h.codeSize)break;
    if(i==nu)die("main outside code");
    memset(&h,0,sizeof(h));
    h.magic=OMAGIC;h.entry=0x8000;h.codeSize=4096;h.bss=512;
    h.flags=A_MULTI|A_PROC;h.reloc=(total+2047u)&0xf800;
    outputIno=os->save(dest,&h,16,0);
    if(!outputIno)die("create");
    created=dest;offset=16;startPages(&h);
    template32(super,4096,h.reloc,0);
    template32(prefix,base,0x0800+total,0x0800+base+entry);
    logicalBlock=base>>9;
    stored=(base+2047u)>>11;
    for(i=0;i<stored;i++)destPage[i]=8+i*8;
    capacity=*os->banks>=3?32:*os->banks>=2?16:0;
    for(i=0;i<nu;i++){
        Unit *u=unitAt(i);
        /* Resident bases are strictly below the 32 KiB limit. */
        if(u->base<0x8000u)relocateUnit(u,0x0800+base);
    }
    flushBlocks();
    finish32(&h);
    for(i=0;i<ovCount;i++){
        u32 end=ovOffset+8192;
        relocateUnit(unitAt(ovUnit[i]),0x0800+base);
        flushBlocks();
        while(ovOffset<end)sendOverlay(zeroBlock);
    }
    endUnits();
    if(!os->chmodx(outputIno))die("chmod");
    if(cleanup)vol->unlink("/tmp/.pcc.o",0);
    return 0;
}
