/* Shared objects and archive members follow the dispatcher. Exported
 * functions in pageable objects receive a stable seven-byte entry. */
static u16 coreIno,coreSize,apiWord;
#define TARGET ((u16*)0x7300)
/* A layout lists initialized byte ranges with no internal relocations.
 * A + prefix places a private constant in the final module. This saves
 * resident storage for grammar tables used solely by the parser loop. */
typedef struct {u16 id,size;u8 local;} Range;
/* Target addresses end at $74ff, DMA starts at $7600. */
#define ranges ((Range*)0x7500)
static u8 rangeCount;
static u16 tail;
static void layout(char *path){
    u16 ino=vol->find(path),n,id;
    char *p,*end;
    if(!ino||vol->size(ino)>511)die("layout size");
    n=vol->size(ino);
    fetch(ino,0,window,n);window[n]=0;p=(char*)window;
    while(*p){
        Range *r=ranges+rangeCount;
        Name65 *s;
        Unit *u;
        if(rangeCount==48)die("layout limit");
        r->local=*p=='+';
        if(r->local)p++;
        end=strchr(p,' ');
        if(!end)die("layout name");
        *end++=0;
        id=lookup(p);
        if(id==ng||OWNER[id]>=parts)die("bad global");
        r->id=id;
        r->size=strtoul(end,&p,10);
        if(!r->size||r->size>4096||(*p&&*p!='\n'))die("layout range");
        if(*p)p++;
        u=units+OWNER[id];
        s=entry65(id,1);
        if(s->value<4096||s->value-4096+r->size>u->h.codeSize)die("global extent");
        TARGET[id]=s->value-4096;
        if(r->local){
            s->value=4096+units[parts-1].h.codeSize+tail;
            tail+=r->size;
            if((u32)units[parts-1].h.codeSize+tail>12288)die("constants overflow");
        }else{
            if(EQ(s->name,"_os")&&r->size==2)apiWord=0x8000+length;
            s->value=length;
            length+=r->size;
            if(length>4096)die("globals full");
        }
        OWNER[id]|=128;
        rangeCount++;
    }
    if(tail){
        u16 last=parts-1;
        if(units[last].h.bss)die("bss tail");
        PAGES[last]=(units[last].h.codeSize+tail+511)>>9;
        if(FIRST[last]+PAGES[last]>127)die("bank limit");
        payload=(u16)(FIRST[last]+PAGES[last])<<9;
    }
}
static void copyRanges(u8 local){
    u8 i;
    for(i=0;i<rangeCount;i++){
        Range *r=ranges+i;
        Unit *u=units+(OWNER[r->id]&127);
        u16 at=0,n;
        if(r->local!=local)continue;
        while(at<r->size){
            n=r->size-at;
            if(n>512)n=512;
            fetch(u->ino,u->at+16+TARGET[r->id]+at,window,n);
            send(window,n);
            at+=n;
        }
    }
}
static void finishBlock(void){
    if(filled){
        memset(window+filled,0,512-filled);
        complete();
    }
}
int program(int argc,char **argv){
    u16 i,id,entry,end;
    u8 gate[7]={0x20,3,0x80};
    char *dest,*map=0;
    Exec h;
    if(argc<4||(!EQ(argv[1],"-o")&&!EQ(argv[1],"-p"))){
        puts80("bld -o|-p file parts [-g plan] [-r resident] [-lc]");return 2;
    }
    open65(&table65,"/tmp/.bld.sym",3,16);
    if(setjmp(jump)){
        close65(&table65);
        if(created)vol->unlink(created,0);
        return 1;
    }
    dest=argv[2];
    if(vol->find(dest))die("output exists");
    coreIno=vol->find(argv[1][1]=='p'?"/lib/bankparse":"/lib/bankcore");
    if(!coreIno||vol->size(coreIno)>2048)die("bankcore");
    length=coreSize=vol->size(coreIno);
    for(i=3;i<argc;i++){
        if(EQ(argv[i],"-g")&&i+1<argc){map=argv[++i];continue;}
        if(EQ(argv[i],"-r")){shared=1;continue;}
        if(EQ(argv[i],"-lc")){shared=1;input("/lib/bank.a");input("/lib/libc.a");}
        else input(argv[i]);
    }
    if(!parts||useC)die("need PCC objects");
    if(map)layout(map);
    recursive=apiWord?lookup("_gen"):ng;
    if(apiWord&&recursive==ng)recursive=lookup("_lower");
    if(recursive<ng&&argv[1][1]=='p')die("use -o");
    id=lookup("_main");
    if(id==ng)id=lookup("_program");
    if(id==ng||OWNER[id]>=parts)die("missing bank entry");
    memset(&h,0,sizeof(h));h.magic=OMAGIC;h.flags=A_CALL|A_BANKED;
    h.entry=0x8000;h.codeSize=4096;h.reloc=payload;
    outputIno=os->save(dest,&h,16,0);
    if(!outputIno)die("create");
    created=dest;offset=16;
    for(i=0;i<coreSize;i+=512){
        u16 n=coreSize-i>512?512:coreSize-i;
        fetch(coreIno,i,window,n);
        if(!i)W(window+0xa2)=apiWord;
        send(window,n);
    }
    end=length;
    for(i=0;i<ng;i++){
        Name65 *s=entry65(i,1);
        u8 unit=OWNER[i];
        if(s->type=='U')die(s->name);
        if(unit>=parts)continue;
        if(end>4089)die("too many gates");
        TARGET[i]=s->value+0x8000;
        s->value=end;end+=7;

    }
    entry=0x8000+GLOBAL(id)->value;
    if(vol->write(outputIno,22,&entry,2)!=2)die("entry");
    for(i=parts;i<nu;i++)relocateUnit(units+i,0x8000);
    if(filled){send(window,filled);filled=0;}
    copyRanges(0);
    for(i=0;i<ng;i++){
        u8 unit=OWNER[i];
        if(unit>=parts)continue;
        gate[3]=FIRST[unit];gate[4]=PAGES[unit];
        /* Only these PCC calls take text in the caller's overlay.
         * Bit 7 means first argument, bit 6 adds the third argument. */
        if(apiWord){
            char *name=GLOBAL(i)->name;
            /* Only these functions have scalar arguments and no references
             * into a suspended caller frame. */
            if(i==recursive||EQ(name,"_layout")||EQ(name,"_bind65")||
               EQ(name,"_recordType")||EQ(name,"_address"))gate[4]|=32;
            else if(EQ(name,"_label65"))gate[4]|=192;
            else if(EQ(name,"_helper"))gate[4]|=64;
            else if(EQ(name,"_emit65")||EQ(name,"_error65"))
                gate[4]|=128;
        }
        /* Local recursion must use the same stack-saving gate as a call
         * from another bank. The layout pass has already consumed OWNER. */
        if(gate[4]&32)OWNER[i]|=128;
        W(gate+5)=TARGET[i];
        send(gate,7);
    }
    memset(window,0,512);
    while(offset<4112)send(window,4112-offset>512?512:4112-offset);
    for(i=0;i<parts;i++){
        relocateUnit(units+i,0x8000);
        if(i+1==parts&&tail){
            if(filled){send(window,filled);filled=0;}
            copyRanges(1);
            memset(window,0,512);
            if((offset-16)&511)send(window,512-((offset-16)&511));
        }else finishBlock();
    }
    close65(&table65);
    if(!os->chmodx(outputIno))die("chmod");
    outs("BANKS ");dec80(parts,1);outs(" RESIDENT ");dec80(end,1);putchar(10);
    return 0;
}
