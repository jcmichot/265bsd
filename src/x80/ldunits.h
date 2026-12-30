/* One write-back page of 23 complete Unit records. The remaining six
 * bytes never hold a partial record. Every object contributes at least one byte to the linked image.
 * The output budget therefore bounds the number of records. Only
 * RAM-backed pages need a directory entry, even for long spills. */
static Store65 unitStore;
static u16 unitPage;
static u8 unitDirty;

static void beginUnits(void){
    units=fastalloc(BLOCK);
    if(!units)die("unit arena full");
    faropen(&unitStore,"/tmp/.ld.units",(u8*)0x7400,(MAXTEXT+22)/23);
}

static Unit *unitAt(u16 id){
    u16 page;
    if(id<23 && !unitPage)return units+id;
    page=id/23;
    if(page!=unitPage){
        if(unitDirty)page65(&unitStore,2,unitPage,units);
        if(page<unitStore.pages)page65(&unitStore,1,page,units);
        else memset(units,0,BLOCK);
        unitPage=page;
        unitDirty=0;
    }
    return units+(id%23);
}

static void endUnits(void){
    /* Both stores are scratch, including any pending dirty page. */
    close65(&unitStore);
    close65(&table65);
}
