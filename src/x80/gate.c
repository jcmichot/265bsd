#include "lib.h"
#include "stream.h"
#ifdef FTP_CLIENT
Stream streams[2];
#define APP "/lib/csftp"
#define LAYER "/lib/ftcp"
#else
Stream streams[1];
#define APP "/lib/csrsync"
#define LAYER "/lib/rtcp"
#endif
u8 remoteIP[4];
u16 serialPort;
extern char _PACKET_SIZE__,_FRAME_SIZE__;
#define BASE ((u8*)0x7006)
/* Only immutable application instructions are displaced. All data, the
 * stack and the return trampoline remain live on a 128 KiB machine. */
u16 operate(u8 op,u8 id,void *buf,u16 n){
    u16 app,layer,len=(u16)&_PACKET_SIZE__,result=0;
    Stream *s=streams+id;
    if(op==READ4&&(s->pos!=s->end||s->fin))goto consume;
    if(op==CLOSE4&&!s->state)return 1;
    app=vol->find(APP);layer=vol->find(LAYER);
    if(!app||!layer)return 0;
    if(vol->read(layer,0,BASE,len)==len)result=packet(op,id,buf,n);
    len+=(u16)&_FRAME_SIZE__;
    while(vol->read(app,22,BASE,len)!=len){
        puts80("Cannot reload " APP ". Press Return to retry.");
        os->getkey();
    }
    if(op!=READ4||!result)return result;
consume:
    if(n>s->end-s->pos)n=s->end-s->pos;
    memcpy(buf,s->bytes+s->pos,n);s->pos+=n;
    return n;
}
