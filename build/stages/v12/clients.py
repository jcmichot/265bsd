"""Combine the WIP4 file protocol decoders with the CS8900A frame driver."""
from pathlib import Path
src=Path('v12')
out=src/'out'
ping=(src/'driver.c').read_text()
base=ping[:ping.index('static u8 ping(')]
parse=ping[ping.index('static u8 parse('):ping.index('static int diagnostic(')]
tcp=ping[ping.index('static u8 segment('):ping.index('/* Client TCP')]
common=parse+(src/'transport.inc').read_text()

def nfs(backend="backend.inc"):
    code=(src/backend).read_text().replace('#include "socket.h"','#define PACKET ((u8*)0xae00)')
    code=code.replace('static u8 *replyBase=(u8*)0xaf78;','')
    a=code.index('    if (n3Port != port)')
    b=code.index('    if (count < 36',a)
    code=code[:a]+'''    remote=port;
    header(17,n3Length+8);
    put(payload,local);put(payload+2,remote);put(payload+4,n3Length+8);
    put(payload+6,0);memcpy(payload+8,N3_TX,n3Length);
    n=transport(n3Length+8);
    put(payload+6,n?n:65535);
    udpLimit=cap;
    if(!sendFrame(n3Length+42)||!awaitPacket(17)||iplen>cap)return 0;
    count=iplen;
    memcpy(replyBase,host,4);
    put(replyBase+4,remote);put(replyBase+6,count-8);

'''+code[b:]
    code=code[:code.index('static u8 n3Open')]+code[code.index('static u8 n3Lookup'):]
    return '#define CS_NFS\n#define N3_READ_ONLY\n'+base+common+code.replace('t = POLLS, ','')+'''
static u8 transfer(char **args){
    local=900;
    memcpy(n3Host,host,4);
    n3Begin(0);
    n3Opaque(args[2],strlen(args[2]));
    return n3RPC(20048,1536)&&n3Handle(n3Root)&&remoteRead(args[3]);
}
'''

def smb():
    code=(src/'smb.inc').read_text().replace('#include "socket.h"','')
    code=code[:code.index('static u8 connect445')]+code[code.index('static void request'):]
    a=code.index('        u16 got,')
    b=code.index('    if (memcmp(PDU',a)
    code=code[:a]+'''        u16 got=0,n;
        if(!sendData(PACKET,bytes+4))return 0;
        do {
            n=take(PACKET+got,CAP+4-got);
            if(!n)return 0;
            got+=n;
        } while(got<4);
        length=((u16)PACKET[2]<<8)|PACKET[3];
        if(W(PACKET)||length<66||length>CAP)return 0;
        while(got<length+4){
            n=take(PACKET+got,CAP+4-got);
            if(!n)return 0;
            got+=n;
        }
        if(got!=length+4)return 0;
    }
'''+code[b:]
    code=code[:code.index('void remoteStop')]+code[code.index('static u8 closeFile'):]
    return '#define FETCH_ONLY\n#define SMB_COMMAND\n'+base+tcp+common+code.replace('tree[4], peer[4]','tree[4]')+'''
static u8 transfer(char **args){
    server=args[1];share=args[2];
    return dial(445)&&login()&&attach()&&remoteReadRange(args[3],0,0);
}
'''

def compile_clients(install):
    codes={'csnfs':nfs(),'cssmb':'#define FUSE_SMB\n'+smb(),'csget':'#define CS_GET\n'+base+tcp+common+(src/'get.inc').read_text()}
    for name,code in codes.items():
        path=out/(name+'.c')
        path.write_text(code+(src/'entry.inc').read_text())
        install(name,path,{"csget":0xa800,"cssmb":0xa7ac}.get(name,0xaf00),'v12/fused.s')
