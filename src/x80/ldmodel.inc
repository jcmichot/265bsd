/* Native 0407 policy. The PCC startup and libc use absolute references
 * to the page-three API. Never relabel that code as X80 or AUX code. */
static u16 front,bank,heapMin,stackMin;
static u8 runtime,large,policy;
static Exec foreground,aux;
static ExecMemory meta;

static u16 number65(char *s){
    u32 value=0;
    if(!*s)die("empty size");
    while(*s){
        if(*s<'0'||*s>'9')die("bad size");
        value=value*10+(*s++-'0');
        if(value>32768UL)die("size overflow");
    }
    return value;
}

static u16 variant(char *path,Exec *h,u8 isBank){
    u16 ino=vol->find(path);
    if(!ino)die(path);
    fetch(ino,0,h,16);
    if(h->magic!=OMAGIC||h->entry!=0x8000||h->syms||!h->codeSize||
       vol->size(ino)!=16UL+h->codeSize+h->data+h->reloc)die("invalid variant");
    if(isBank){
        fetch(ino,16,window,12);
        if(h->flags!=(A_MULTI|A_PROC)||h->codeSize!=4096||h->data||
           h->bss!=512||h->reloc>59392u||!h->reloc||(h->reloc&2047)||
           memcmp(window+3,"MP1",3)||memcmp(window+8,"BR32",4))die("bad BRK32");
    }else if(h->flags!=A_CALL||h->reloc||
             (u32)h->codeSize+h->data+h->bss>16384)die("bad X80");
    return ino;
}

/* Reuse the relocation window only between complete output phases. */
static void copyVariant(u16 ino,u16 n){
    u16 at=16,k;
    while(n){
        k=n>BLOCK?BLOCK:n;
        fetch(ino,at,window,k);
        send(window,k);
        at+=k;n-=k;
    }
}

static void choose(Exec *h){
    u32 need=(u32)length+heapMin;
    if(!stackMin||stackMin>2048||need>32768UL)die("bad memory budget");
    large=need+stackMin>6912;
    if(large&&!bank)die("need -B BRK32");
    if(!runtime){
        if(large)*h=aux;
        else {h->flags=A_PROC;h->bss=512;}
        return;
    }
    /* No relocation records remain after relocateUnit at $8000.
     * The kernel keeps a zero-record R65B at that base. */
    memcpy(meta.signature,"R65B",4);
    meta.text=length;meta.zp=64;meta.stackMin=stackMin;meta.heapMin=heapMin;
    if(front)*h=foreground;
    else h->codeSize=1;
    h->flags|=A_AUTO|A_PROC;
    h->syms=sizeof(meta)+length;
    if(large){h->syms+=4096;h->reloc=aux.reloc;}
    if(16UL+h->codeSize+h->data+h->syms+h->reloc>65535UL)die("output too large");
}
