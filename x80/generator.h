/* Shared specification reader and buffered K&R source writer. */
#include "lib.h"
#include <setjmp.h>
static jmp_buf abortGen;
static char source[2049],buf[256],*cur,*post,*dest;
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
        node=os->save(dest,buf,used,0);
        if(!node)fail("cannot create output");
    }else if(vol->write(node,offset,buf,used)!=used)fail("write error");
    offset+=used;used=0;
}
static void startFile(char *name){
    node=offset=0;dest=name;
    if(!stdoutMode&&vol->find(name))fail("output exists");
}
static void ch(char c){
    if(stdoutMode)putchar(c);
    else{
        buf[used++]=c;
        if(used==sizeof(buf))drain();
    }
}
static void gen(char *p){while(*p)ch(*p++);}
static void num(int n){char b[8];itoa(n,b,10);gen(b);}
static char *blank(char *s){while(*s&&*s<=' ')s++;return s;}
static char *loadSpec(char *path){
    u16 i=vol->find(path),size;
    char *p,*q;
    if(!i||vol->size(i)>2048)fail("missing input or over 2048 bytes");
    size=vol->size(i);i=vol->read(i,0,source,size);
    if(i!=size)fail("read failed");
    source[i]=0;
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
