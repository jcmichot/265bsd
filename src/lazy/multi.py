"""Rebuild from the exact previous image. Run from the build directory."""
from pathlib import Path
from hashlib import sha256
import subprocess,sys
sys.path.insert(0,'tools')
from installbin import Volume
from aout import image
p=Path('lazy')
v=Volume(bytearray(Path('265bsd-x80-net.po').read_bytes()))
assert sha256(v.data).hexdigest()=='141f80b49e03ea7427773d842f3b0df423ca67f548918de8a283e251b2f0e14f'
lib=v.entries(2)['lib']
def asm(n):
    subprocess.run(['cl65','-t','none','--cpu','65c02','-Ln','labels','-o',n,n+'.s'],cwd=p,check=True)
    return (p/n).read_bytes()
def put(i,data):v.data[i:i+len(data)]=data
def k(a):return 1026*512+a-0x1000
def reserve(name,n):
    v.file(lib,name,bytes(n*512),0o100600)
    return list(v.blocks(v.entries(lib)[name]))
# The indirect block breaks contiguity. Use the verified linear extent
# after it for scratch, command memory, stacks and the descriptor table.
g=reserve('.gate',2)
slots=[reserve('.ctx'+str(i),57)[11:] for i in range(4)]
assert all(b==list(range(b[0],b[0]+46)) for b in slots)
(p/'slots.inc').write_text(f'''.setcpu "65C02"
gate={g[0]}
restore={g[1]}
occupied=$503f
running=$5040
current=$5041
wide=$5042
.macro table
lo: .lobytes {','.join(str(b[0]) for b in slots)}
hi: .hibytes {','.join(str(b[0]) for b in slots)}
bits: .byte 1,2,4,8
.endmacro
''')
b=asm('switch')
# Export only the resident addresses needed by the disk overlays.
symbols = ['.include "slots.inc"']
shared = set('active slo shi tick choice request cursor fetch call cleanup'.split())
for row in (p/'labels').read_text().splitlines():
    _, address, name = row.split()
    if name[1:] in shared:
        symbols.append(f'{name[1:]}=${address}')
assert len(symbols) == len(shared)+1
(p/'symbols.inc').write_text('\n'.join(symbols)+'\n')
# Relocate the original cooperative yield body ahead of the stop handler.
# Its internal branches are relative, and all external calls stay fixed.
put(g[0]*512,v.data[k(0x1906):k(0x198e)])
for addr,n in [(k(0x1906),136),(k(0x19d3),17),(k(0x1e6a),25),(k(0x4cb4),3),(65257*512+13,7)]:
    put(addr,b[:n])
    b=b[n:]
assert not b
put(k(0x503f),bytes(4))
put(g[0]*512+136,asm('save'))
put(g[1]*512,asm('resume'))
for n,s,a in [('xj','manager',0x7000),('xs','classic',0x8000)]:
    v.file(10 if n=="xj" else lib,n,image(asm(s),4,entry=a),0o101555)
b=asm('dispatch')
for a,n in [(0x8c91,50),(0x97e1,82),(0x87cf,22)]:
    put(65132*512+a-0x8600,b[:n])
    b=b[n:]
old=Volume(bytearray(Path('265bsd-smb-ctrl.po').read_bytes()))
assert sha256(old.data).hexdigest() == '76757f0563c48ad24a167b8acd594dee7638166eab62b3fc35aa2ec1802bc7fd'
# Restore ordinary X80 commands without the old command-specific traps.
for n in ('dd','cksum'):
    i=v.entries(10)[n]
    v.file(10,n,old.bytes(old.entries(10)[n]),v.word(v.node(i)),sha256(v.bytes(i)).hexdigest())

# The resident comparison uses the full high word and an optional
# sub-window inside it. The sector numbers remain relative to 64 KiB.
put(k(0x4191),bytes.fromhex('208119'))
put(k(0x5043),bytes.fromhex('d00c'))
def band(code,smb):
    mask=0xe0 if smb else 0
    check=f'(REG(0x1987)!={mask} || REG(0x1989)!=(REG(0x664b)&{mask}))'
    code=code.replace('if (U16(0x68dd)!=',f'if ({check} || U16(0x68dd)!=')
    code=code.replace('U16(0x68dd)=U16(0x664c);',f'''U16(0x68dd)=U16(0x664c);
        REG(0x1987)={mask};
        REG(0x1989)=REG(0x664b)&{mask};''')
    if smb:
        # Mounted reads need at most 1024 bytes plus SMB framing.
        code=code.replace('0xaebc)', '0xb000)').replace('#define CAP 4176', '#define CAP 2048')
        # Only the disk staging path is used by a mounted filesystem.
        code=code[:code.index('static u8 ramPages;')]+"""
static u8 stage(u16 sector, u8 *src) {
    return transfer(2,sector,src);
}
"""+code[code.index('static u8 chunk('):]
        code=code.replace('if(storeAligned(data,n))return 1;', '')
        code=code.replace('ramPages=0;', 'commandId=255; status=0xffffffffUL;')
        code=code.replace('PDU[4] = 64;', 'status=0xffffffffUL; PDU[4] = 64;')
        code=code.replace('#undef RECORD',read(out/'report.inc')+'\n#undef RECORD')
        code=code[:code.index('    if(ok && ramPages)')]+'    if (!ok && REG(0xc000)!=0x83) reportRead();\n    return ok;\n}\n'
        code=code.replace('id=band-6;', 'id=band-6; start |= (u16)(REG(0x664b)&224)<<8;')
        code=code.replace('amount > 65536UL','amount > 8192UL').replace('amount = 65536UL','amount = 8192UL')
        code=code.replace('nextPage=208;', 'nextPage=208+((REG(0x664b)&224)>>1);')
    return code
