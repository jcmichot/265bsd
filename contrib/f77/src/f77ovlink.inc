/* One genuine BRK32 overlay at $A000-$BFFF.
 * Included by a private copy of the system X80 relocation engine.
 * The resident 2 KiB startup calls BRK 81 to load this complete window.
 * All program code and data live in that window; no cross-overlay calls,
 * no heap. The selected libc is the same as for normal ld32. */
#define OVERLAY_SIZE 8192u
#define RESIDENT_SIZE 2048u
static u8 zeros[BLOCK];
static void emitBlock(void){send(window,BLOCK);}

int program(int argc,char **argv)
{
    static char *dest;
    u16 i,j,entry,super,prefix;
    Exec h;
    dest="a.out";
    begin65();
    if(setjmp(jump)){
        endUnits();
        if(created)vol->unlink(created,0);
        return 1;
    }
    beginUnits();
    for(i=1;i<argc;i++){
        if(EQ(argv[i],"-o")&&i+1<argc)dest=argv[++i];
        else if(EQ(argv[i],"-lc"))input("/lib/libc32.a");
        else if(*argv[i]=='-')die("overlay option");
        else input(argv[i]);
    }
    if(!nu||useC||vol->find(dest))die("need PCC objects and new output");
    if(length>OVERLAY_SIZE)die("overlay exceeds 8K");
    for(i=0;i<ng;i++)if(GLOBAL(i)->type=='U')die(GLOBAL(i)->name);
    if(lookup("_malloc")!=ng||lookup("_free")!=ng||lookup("_calloc")!=ng||
       lookup("_realloc")!=ng||lookup("_sbrk")!=ng||lookup("_brk")!=ng)
        die("overlay heap unsupported");
    j=lookup("_main");
    if(j==ng||GLOBAL(j)->type!='T')die("main");
    entry=GLOBAL(j)->value;
    for(i=0;i<nu;i++)if(entry>=unitAt(i)->base&&
        entry<unitAt(i)->base+unitAt(i)->h.codeSize)break;
    if(i==nu)die("main outside code");
    super=vol->find("/lib/f77super");
    prefix=vol->find("/lib/f77boot");
    if(!super||!prefix||vol->size(super)!=4096||vol->size(prefix)!=RESIDENT_SIZE)
        die("overlay runtime missing");
    memset(&h,0,sizeof(h));h.magic=OMAGIC;h.entry=0x8000;
    h.codeSize=4096;h.bss=512;h.flags=A_MULTI|A_PROC;
    h.reloc=RESIDENT_SIZE+OVERLAY_SIZE;
    outputIno=os->save(dest,&h,16,0);
    if(!outputIno)die("create");
    created=dest;offset=16;startPages(&h);
    for(i=0;i<4096;i+=BLOCK){fetch(super,i,window,BLOCK);send(window,BLOCK);}
    for(i=0;i<RESIDENT_SIZE;i+=BLOCK){
        fetch(prefix,i,window,BLOCK);
        if(!i){W(window+3)=0x1000;W(window+26)=0xa000+entry;}
        send(window,BLOCK);
    }
    capacity=0; /* The output is one 8 KiB window, written sequentially. */
    for(i=0;i<nu;i++)relocateUnit(unitAt(i),0xa000);
    if(filled){memset(window+filled,0,BLOCK-filled);complete();}
    drain();
    while(offset<4112u+RESIDENT_SIZE+OVERLAY_SIZE)send(zeros,BLOCK);
    finishPages();
    endUnits();
    if(!os->chmodx(outputIno))die("chmod");
    return 0;
}
