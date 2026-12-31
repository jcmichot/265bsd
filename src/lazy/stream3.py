"""Rebuild the four overlays and dd on the standard sequential image."""
from pathlib import Path
src=Path('lazy/flow.py').read_text()
exec(src[:src.index('exec(readers.replace')])
# The W5100 auto-increment port is already primed for whole pages.
# Keep the point of ring wrap unchanged and amortize the branch.
burst=read('v12/out/burst.s').replace('.repeat 4','.repeat 8',1).replace('bra next','jmp next').replace('bne next','beq :+\n        jmp next\n:')
burst=burst.replace('beq done','bne :+\n        rts\n:')
(out/'pages.s').write_text(burst)
builder=builder.replace('-m {p}.map','-g -Ln {p}.lbl -m {p}.map')
exec(builder[builder.index('def cc('):builder.index('def net(')])
exec(builder[builder.index('def overlay('):builder.index("exec(read(out/'netjob.py')")].replace('v12/out/burst.s','lazy/pages.s').replace('0xb000 if multi','0xb3c0 if multi'))
prior=flow
def flow(code,cs,smb):
    code=prior(code,cs,smb)
    if smb:
        # SMB2 RemainingBytes is a sequential hint, never a second MID.
        code=code.replace('request(8, 49);','request(8, 49); D(BODY+40)=left-want;')
    elif not cs:
        # Send the next RPC before writing the last validated UDP payload.
        # The W5100 ring is independent of replyBase until recvbuf runs.
        code=code.replace('static u8 n3RPC(', 'static u8 *pendingData; static u16 pendingLen;\nstatic u8 n3RPC(')
        code=code.replace('    /* UDP delivers', """    if(pendingLen){
        if(!chunk(pendingData,pendingLen))return 0;
        pendingLen=0;
    }
    /* UDP delivers""")
        code=code.replace('    if(cachedHandle)memcpy', '    pendingLen=0; if(cachedHandle)memcpy')
        code=code.replace('if(n3Error || (n && !chunk(rpcData,n)))return 0;', """if(n3Error)return 0;
        if(!eof && n && left>n){pendingData=rpcData;pendingLen=n;}
        else if(n && !chunk(rpcData,n))return 0;""")
    # The first sector satisfies the resident VFS request. All packets
    # still pass through the normal TCP/RPC length and status checks.
    i=code.index('static u8 stage(')
    j=code.index('static u8 chunk(',i)
    code=code[:i]+'''static u8 stage(u16 sector,u8 *src) {
    if(REG(0x68b3)==0xd3 && sector!=208)return 1;
    return transfer(2,sector,src);
}
'''+code[j:]
    if cs and smb:
        # Fragments have already passed TCP and SMB framing checks. Avoid
        # assembling discarded bytes into V7 sectors after the first one.
        i=code.index('    while (n) {',code.index('static u8 chunk('))
        code=code[:i]+"""    if(REG(0x68b3)==0xd3 && nextPage>208){
        used=0;
        return 1;
    }
"""+code[i:]
    i=code.rindex('    return ok;')
    return code[:i]+'''    if(ok && REG(0x68b3)==0xd3 && amount==65536UL)
        REG(0x68b4)=0xad;
'''+code[i:]
exec(src[src.index('exec(readers.replace'):src.index("Path('flow.po')")])
exec(read(out/'expand.py'))
code=read(out/'ddcmd.c').replace('if(!openInput(ifile)){',
    'REG(0x1e81)=0; if(!openInput(ifile)){if(REG(0x1e81))return 1;')
i=code.index('            want=left>')
code=code[:i]+read(out/'sink.inc')+code[i:]
code=code.replace('if(readInput(ibuf,want)!=want){','if(readInput(ibuf,want)!=want){failedRead:')
# Direct full and partial V7 file reads to dd's own I/O buffer.
header=read('x80/v7input.h').replace('if(vol->read(source,position,page,n)!=n)return -1;', """if(n>count-done)n=count-done;
                if(vol->read(source,position,p+done,n)!=n)return -1;
                goto consumed;""").replace('        done+=n;', 'consumed: done+=n;')
code=code.replace('#include "v7input.h"',header)
flags='-Os -D BSD65_SOURCE_TREE -D LONG_ARGS -C x80/x20.cfg x80/start.s SOURCE lazy/extended.c'
exe=bytearray(image(cc('bulkdd',code,flags,0xbd00),4,entry=0x7000))
exe[19:22]=b'AV1'
install('dd',bytes(exe))
Path('stream.po').write_bytes(v.data)
