/* Only Pascal passes using the foreground 1536-byte code window include
 * this file. V7 is the authoritative copy. Extra banks cache pages
 * through the X80 far allocator, without creating any temporary files. */
#include <setjmp.h>
static jmp_buf overlay_error;
static void ov_fail(void) { longjmp(overlay_error,1); }
#define PAGE_ERROR(msg) ov_fail()
#include "faralloc.h"
#define CODE_WINDOW ((u8 *)0x0a00)
static Store65 code_store;
static u8 frames[48], cached[16], current_page;
static u16 page_file;
static void select_page(u8 id)
{
    if(!id || id==current_page)return;
    if(!page_file){
        page_file=vol->find(OVERLAY_PATH);
        if(!page_file)ov_fail();
        farinit(1);
        faropen(&code_store,0,frames,sizeof(frames));
    }
    if(cached[id]){
        for(u8 j=0;j<3;j++)
            page65(&code_store,1,cached[id]-1+j,CODE_WINDOW+512*j);
    }else{
        if(vol->read(page_file,(u16)(id-1)*1536,CODE_WINDOW,1536)!=1536)ov_fail();
        if(nextFrame+3<=endFrame && code_store.pages+3<=sizeof(frames)){
            cached[id]=code_store.pages+1;
            for(u8 j=0;j<3;j++)
                page65(&code_store,2,code_store.pages,CODE_WINDOW+512*j);
        }
    }
    current_page=id;
}
