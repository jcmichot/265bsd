/* Shared specification reader and buffered K&R source writer. */
#include "lib.h"
#include <setjmp.h>
static jmp_buf abortGen;
/* A long pipe stores a 256-byte prefix and whole 512-byte blocks.
 * Its last block can extend 256 bytes past the 6144-byte input limit.
 * Borrow the output buffer for this padding before generation starts.
 * Use one array so every block read stays within the allocated object.
 */
#define SPEC_MAX 6144u
#define OUT_SIZE 256u
static char source[SPEC_MAX + 1 + OUT_SIZE],*cur,*post,*dest;
#define OUT_BUF (source + SPEC_MAX + 1)
static u16 node,offset;
static u8 stdoutMode;
static unsigned used;
static void fail(char *s){
    if(node)vol->unlink(dest,0);
    outs(os->command);outs(": ");puts80(s);
    longjmp(abortGen,1);
}
static void drain(void){
    if(!used)return;
    if(offset>65535u-used)fail("output limit");
    if(!node){
        node=os->save(dest,OUT_BUF,used,0);
        if(!node)fail("cannot create output");
    }else if(vol->write(node,offset,OUT_BUF,used)!=used)fail("write error");
    offset+=used;used=0;
}
static void startFile(char *name){
    node=offset=0;dest=name;
    if(!stdoutMode&&vol->find(name))fail("output exists");
}
static void ch(char c){
    if(stdoutMode)putchar(c);
    else{
        OUT_BUF[used++]=c;
        if(used==OUT_SIZE)drain();
    }
}
static void gen(char *p){while(*p)ch(*p++);}
static void num(int n){char b[8];itoa(n,b,10);gen(b);}
static char *blank(char *s){while(*s&&*s<=' ')s++;return s;}
static char *loadSpec(char *path){
    u16 i,size,block;
    char *p,*q;
    if(*os->input && (!path || !strcmp(path,"-"))){
        size=*os->length;
        if(size>SPEC_MAX)fail("input over 6144 bytes");
        if(size<=768)memcpy(source,*os->input,size);
        else{
            memcpy(source,*os->input,256);
            block=*os->swapBase+(*os->input==(u8*)0xa00?64:159);
            for(i=256;i<size;i+=512)
                if(!os->block(1,block++,source+i))fail("pipe read failed");
        }
    }else{
        i=vol->find(path);
        if(!i||vol->size(i)>SPEC_MAX)fail("missing input or over 6144 bytes");
        size=vol->size(i);
        if(vol->read(i,0,source,size)!=size)fail("read failed");
    }
    source[size]=0;
    p=strstr(source,"%%");
    if(!p)fail("missing %%");
    *p=0;cur=p+2;
    post=strstr(cur,"%%");
    if(post){*post=0;post+=2;}else post="";
    p=blank(source);
    if(!strncmp(p,"%{",2)){
        q=strstr(p,"%}");
        if(!q)fail("missing %}");
        *q=0;gen(p+2);ch(10);p=blank(q+2);
    }
    return p;
}
/* Scan a balanced action, leaving braces inside C literals untouched. */
static char *action(void){
    char *a=cur;
    u8 depth=0,quote=0;
    do{
        char c=*cur++;
        if(!c)fail("unclosed action");
        if(quote){
            if(c=='\\'&&*cur)cur++;
            else if(c==quote)quote=0;
        }else if(c==34||c==39)quote=c;
        else if(c=='{')depth++;
        else if(c=='}')depth--;
    }while(depth);
    return a;
}
