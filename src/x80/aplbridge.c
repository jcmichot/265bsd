#include "lib.h"
#include "aplsave.h"
/* Cache immutable, zero-filled overlays. V7 uses only the first 6 KiB.
 * Frames 96..118 hold the resident code, 119..130 the V7 writer,
 * 131..153 the text, video or index overlay and 154..176 the catalog writer. */
#define invoke() ((u8 (*)(void))0x8000)()
static u8 load(u16 file,u8 slot,u8 count){
    static const u8 start[]={96,119,131,154};
    u16 span=((u16)start[slot]<<8)|count;
    u16 n=count==12?6144:OVERLAY_SIZE;
    u8 *tag=JOB->tags+slot;
    if(JOB->inRAM&&*tag==JOB->kind){
        JOB->frames(span);
        return 1;
    }
    if((*JOB->api->volume)->read(file,slot?0:16,(void*)0x8000,n)!=n)return 0;
    if(JOB->inRAM){
        JOB->frames(span|128);
        *tag=JOB->kind;
    }
    return 1;
}
u8 overlayMain(void){
    u8 saved[32];
    u8 result=0,n=(JOB->index||JOB->kind>=5)?23:12;
    if(JOB->inRAM&&JOB->tags[0]<n){
        JOB->frames(0x6080|n);
        JOB->tags[0]=n;
    }
nextOverlay:
    if(load(JOB->writer,JOB->index?3:n==23?2:1,n)){
        result=invoke();
        if(result==7)goto nextOverlay;
    }else result=0;
    if(result==1&&JOB->index){
        /* The DOS catalog borrows the descriptor page while scanning.
         * Only its fixed header is needed after indexing. */
        memcpy(saved,JOB,sizeof(saved));
        result=load(JOB->index,2,n)&&invoke()?1:0;
        memcpy(JOB,saved,sizeof(saved));
    }
    if(JOB->inRAM)JOB->frames(0x6000|n);
    else while(!load(JOB->mainFile,0,n)){
        JOB->api->print("CHECK DISK AND PRESS RETURN\n");
        while(REG(0xc000)!=141)if(REG(0xc000)&128)REG(0xc010)=0;
        REG(0xc010)=0;
    }
    return result;
}
