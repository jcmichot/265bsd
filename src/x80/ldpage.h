/* One relocatable object per overlay. Resolve externals once for all pages. */
#define MAX_OV 20
static u16 ovUnit[MAX_OV];
static u8 ovCount;
#ifdef PCCWIN
static u16 stride;
#endif

static void addOverlay(char *path){
    u16 resident=length,slot=nu;
    if(ovCount==MAX_OV)die("too many overlays");
    length=0;
    input(path);
    if(nu!=slot+1||unitAt(slot)->at||!unitAt(slot)->h.codeSize||
       length>8192)die("bad overlay object");
#ifdef PCCWIN
    if(length>stride)stride=(length+127)&0xff80;
#endif
    ovUnit[ovCount++]=slot;
    length=resident;
}

/* Once the heap runtime is selected, origin is known. Local references
 * use the unit base and external references use its exported values. */
static void rebaseOverlay(Unit *u,u16 displacement){
    u16 i,id;
    Name65 *s;
    u->base=displacement;
    unitDirty=1;
    nameStart=65535u;
    i=(u->h.syms-6)/16;
    while(i){
        s=readName(u,--i);
        if(s->type=='T'){
            id=lookup(s->name);
            if(id==ng)die("missing overlay symbol");
            entry65(id,1)->value+=u->base;
        }
    }
}

