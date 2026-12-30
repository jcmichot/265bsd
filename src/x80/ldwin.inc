/* Native cc -V on X80 and classic BRK. Keep the existing executable
 * headers intact. A sibling .ov holds equal-size, zero-padded slots.
 * The loader gets its absolute path so that later chdir is harmless. */
#include "ldpage.h"
static char side[48];
static u8 madeSide;
static u16 resident,stub,loader,loaderSize;

static void sideName(char *out){
    char *tail=strrchr(out,'/');
    if(strlen(tail?tail+1:out)>11)die("name too long for .ov");
    if(*out!='/'){
        if(strlen(os->cwdName)>43)die("cwd too long");
        strcpy(side,os->cwdName);
        if(!EQ(side,"/"))strcat(side,"/");
    }
    if(strlen(side)+strlen(out)>44)die("overlay path too long");
    strcat(side,out);
    strcat(side,".ov");
    if(vol->find(side))die("overlay exists");
}

static u16 address(char *name){
    u16 id=lookup(name);
    if(id==ng||GLOBAL(id)->type!='T'||GLOBAL(id)->value>=resident)
        die("resident definition required");
    return 0x8000u+GLOBAL(id)->value;
}

/* Complete one stream, including its partial final block. capacity=0
 * deliberately avoids queueing blocks from different output files. */
static void padTo(u32 end){
    u16 n;
    send(window,filled);
    filled=0;
    if(offset>end)die("slot overflow");
    memset(window,0,BLOCK);
    while(offset<end){
        n=end-offset>BLOCK?BLOCK:end-offset;
        send(window,n);
    }
}

int program(int argc,char **argv){
    char *dest;
    u16 i,id,entry,mainAddress,limit;
    u8 x;
    Exec h;
    begin65();
    if(setjmp(jump)){
        endUnits();
        if(created)vol->unlink(created,0);
        if(madeSide)vol->unlink(side,0);
        if(cleanup)vol->unlink("/tmp/.pcc.o",0);
        return 1;
    }
    beginUnits();
    if(argc>=7&&EQ(argv[1],"-P")&&EQ(argv[5],"/tmp/.pcc.o"))cleanup=1;
    i=1+cleanup;
    if(argc<i+6||!EQ(argv[i],"-o"))die("use cc -V");
    dest=argv[++i];
    if(vol->find(dest))die("output exists");
    sideName(dest);
    x=EQ(argv[++i],"/lib/crtx80.o");
    if(!x&&!EQ(argv[i],"/lib/crt0.o"))die("startup");
    stub=x?3:6;
    loader=vol->find(x?"/lib/winx80":"/lib/winbrk");
    if(!loader||vol->size(loader)>BLOCK||vol->size(loader)<58)die("overlay runtime");
    loaderSize=vol->size(loader);
    length=stub+loaderSize;
    if(!x)i++; /* emit the six-byte BRK startup below */
    for(;i<argc;i++){
        char *a=argv[i];
        if(EQ(a,"-V")&&i+1<argc)addOverlay(argv[++i]);
        else if(EQ(a,"-K")||EQ(a,"-X"))continue;
        else input(EQ(a,"-lc")?"/lib/libc.a":a);
    }
    if(!nu||!ovCount||useC)die("need resident and overlay objects");
    resident=length;
    limit=x?16384:7168;
    memset(&h,0,sizeof(h));
    if(!x&&(lookup("_envptr")!=ng||lookup("_getenv")!=ng||
        lookup("_setenv")!=ng||lookup("_putenv")!=ng||
        lookup("_unsetenv")!=ng||lookup("_execve")!=ng)){
        limit=6912;h.bss=512;
    }
    if((u32)resident+stride>limit)die("resident plus window too large");
    id=lookup("_overlay");
    if(id==ng||GLOBAL(id)->type!='U')die("call overlay(index)");
    entry65(id,1)->type='A';
    entry65(id,1)->value=0x8000u+stub;
    for(i=0;i<ng;i++)if(GLOBAL(i)->type=='U')die(GLOBAL(i)->name);
    for(i=0;i<ovCount;i++)rebaseOverlay(unitAt(ovUnit[i]),resident);
    mainAddress=address("_main");
    for(i=0;i<nu;i++){
        Unit *u=unitAt(i);
        if(mainAddress>=0x8000u+u->base&&
           mainAddress<0x8000u+u->base+u->h.codeSize)break;
    }
    if(i==nu)die("main outside resident code");
    h.entry=0x8000;h.magic=OMAGIC;
    /* BRK process snapshots and heap accounting must include the window. */
    h.flags=x?A_CALL:A_PROC;
    h.codeSize=x?resident:resident+stride;
    entry=x?address("_xstart"):mainAddress;
    outputIno=os->save(dest,&h,16,0);
    if(!outputIno)die("create");
    created=dest;offset=16;
    window[0]=x?0x4c:0x20;W(window+1)=entry;
    window[3]=0x4c;W(window+4)=0x306;
    send(window,stub);
    fetch(loader,0,window,loaderSize);
    window[3]=ovCount;
    W(window+4)=0x8000u+resident;
    W(window+6)=stride;
    strcpy((char*)window+8,side);
    if(x)W(window+56)=address("_x80api");
    send(window,loaderSize);
    for(i=0;i<nu;i++){
        Unit *u=unitAt(i);
        if(u->base<resident)relocateUnit(u,0x8000u);
    }
    padTo(16u+h.codeSize);
    id=outputIno;
    outputIno=vol->create(side,0);
    if(!outputIno)die("cannot create .ov");
    madeSide=1;offset=0;
    for(i=0;i<ovCount;i++){
        relocateUnit(unitAt(ovUnit[i]),0x8000u);
        padTo((u32)(i+1)*stride);
    }
    endUnits();
    if(!os->chmodx(id))die("chmod");
    if(cleanup)vol->unlink("/tmp/.pcc.o",0);
    return 0;
}
