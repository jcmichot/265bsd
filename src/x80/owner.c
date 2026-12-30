/* Numeric V7 owner and mode commands for the primary volume.
 * Bit 01000 belongs to the X80 loader. Preserve all non-rwx bits. */
#include "lib.h"
#include <string.h>
static u16 node[32];

static u8 parse_num(char *p,u8 base,u16 *value)
{
    u32 v=0;
    if(!*p)return 0;
    while(*p){
        if(*p<'0'||*p>='0'+base)return 0;
        v=v*base+(*p++-'0');
        if(v>32767)return 0;
    }
    *value=v;
    return 1;
}

int program(int argc,char **argv)
{
    Identity *me=os->ids+*os->suDepth;
    u16 ino,value;
#ifdef CMD_id
    outs("uid=");dec80(me->uid,0);
    outs(" gid=");dec80(me->gid,0);
    outs(" user=");outs(me->name);
    for(value=0;value<4 && me->extra[value]!=65535u;value++){
        outs(" +");dec80(me->extra[value],0);
    }
    putchar(10);
    return 0;
#else
#ifdef LONG_ARGS
    int index;
    if(argc<3){puts80("expected number and path");return 1;}
    for(index=2;index<argc;index++){
        ino=vol->find(argv[index]);
#else
    if(argc!=3){puts80("expected number and path");return 1;}
    ino=vol->find(argv[2]);
#endif
    if(!ino||ino>8192||!os->getinode(ino,(u8*)node,0))goto error;
#ifdef CMD_chmod
    if(me->uid && me->uid!=node[2])goto error;
    if(!parse_num(argv[1],8,&value)||value>06777||(value&01000)||(me->uid&&(value&06000)))goto error;
    node[0]=(node[0]&~06777)|value;
#else
    if(me->uid||!parse_num(argv[1],10,&value))goto error;
#ifdef CMD_chown
    node[2]=value;
#else
    node[3]=value;
#endif
    node[0]&=~06000;
#endif
#ifdef LONG_ARGS
        if(!os->getinode(ino,(u8*)node,1))goto error;
    }
    return 0;
#else
    if(os->getinode(ino,(u8*)node,1))return 0;
#endif
error:
    puts80("invalid argument or permission denied");
    return 1;
#endif
}
