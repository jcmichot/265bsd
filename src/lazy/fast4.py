"""Generate the stream reader from the previous build with two hot paths."""
from pathlib import Path
src3=Path('lazy/stream3.py').read_text()
def replace_once(text, old, new):
    assert text.count(old)==1,old
    return text.replace(old,new)

def tcp_stream(code):
    # Allow for a slow peer before resending an ACK on the LANceGS.
    code=replace_once(code,"i=lance?480:9000","i=lance?1800:9000")
    # The initial fragment carries SMB framing and must stay in PACKET.
    # Later payloads can be consumed in place before the ACK reuses frame.
    code=replace_once(code,'if(n)frameCopy(out,payload+off,n);','''if(n){
            if(out)frameCopy(out,payload+off,n);
            else if(!chunk(payload+off,n))break;
        }''')
    return replace_once(code,'''                received=take(PACKET,CAP);
                if(!received)return 0;''','''                if(skip){
                    received=take(PACKET,CAP);
                    if(!received)return 0;
                }else{
                    /* No more SMB header bytes. Never accept more than
                     * the validated SMB DataLength, even across a FIN. */
                    while(remaining){
                        bytes=take(0,remaining);
                        if(!bytes)return 0;
                        remaining-=bytes;
                    }
                    break;
                }''')

# The VFS accepts contiguous reads larger than a sector. Preserve short
# records at EOF and keep sector-sized physical disk and pipe reads.
def bulk_input(header):
    header=replace_once(header,'if(n>count-done)n=count-done;', '')
    return replace_once(header,'n=limit-position>512?512:(u16)(limit-position);', """n=source && !isDisk(source)?count-done:512;
            if(limit-position<n)n=(u16)(limit-position);""")

def wiz_stream(code):
    sock=Path('kernel-src/socket.h').read_text()
    sock=sock[:sock.index('static u16 recvbuf(')]+Path('lazy/rx4.inc').read_text()
    code=replace_once(code,'#include "socket.h"',sock)
    code=replace_once(code,'recvbuf(CTRL, p, left)','recvbuf(p,left)')
    return replace_once(code,'if (!openport(CTRL, source++, 1))','rxLeft=0; if (!openport(CTRL, source++, 1))')

# Both software TCP cards bind alternating absolute byte ports. On
# complete pages four pairs share a single branch. Tails stay unchanged.
asm=Path('tmp5/crystal.s').read_text()
asm=asm.replace('        sta lowIn+1','        sta lowIn+1\n'+''.join(f'        sta pairs+{1+i*12}\n' for i in range(4)))
asm=asm.replace('        sta highIn+1','        sta highIn+1\n'+''.join(f'        sta pairs+{7+i*12}\n' for i in range(4)))
asm=replace_once(asm,'        bne pair\nlimit:',""" .if reading
        beq limit
pairs:
        .repeat 4
        lda $c000
        sta (ptr1),y
        iny
        lda $c001
        sta (ptr1),y
        iny
        .endrepeat
        bne pairs
        bra next
.else
        bne pair
.endif
limit:""")
Path('tmp5/rx4.s').write_text(asm)
src3=src3.replace("builder=builder.replace('-m", """builder=builder.replace("driver='crystal' if smb", "driver='rx4' if smb")
builder=builder.replace('-m""")
src3=replace_once(src3,'    code=prior(code,cs,smb)','''    code=prior(code,cs,smb)
    if cs and smb:code=tcp_stream(code)
    if smb and not cs:code=wiz_stream(code)''')
src3=replace_once(src3,"code=code.replace('#include \"v7input.h\"',header)", "code=code.replace('#include \"v7input.h\"',bulk_input(header))")
exec(src3.replace("Path('stream.po')","Path('fast.po')"))
