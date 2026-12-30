"""Monter les six feuilles LLVM sur le vecteur BRK principal uniquement."""
from pathlib import Path
import re
p=Path('hw.s')
base=Path('w/hw-original.s')
if not base.exists():base.write_bytes(p.read_bytes())
asm=Path('w/fast.s').read_text()
def leaf(name):
    body=asm.split('\nquick'+name+':',1)[1].split('.Lfunc_end',1)[0]
    body=body.replace('.LBB','fastBB').replace('jsr\tslow','jmp dispatch')
    assert '__rc' not in body and 'jsr' not in body
    body=re.sub(r'\b(pid|maxproc|owners|tasks|identities|suDepth)\b',r'_\1',body)
    return 'fast'+name+':'+body.replace('\trts','\tbra fastReturn')
# Le retour conserve la valeur ABI en mémoire et restaure A depuis la pile.
ret="""
.import _owners, _suDepth, _identities
fastReturn:
    sta $9f03
    ply
    plx
    pla             ; discard interrupted A, leave status for RTI
    lda $9f03
    rti
"""
order=[(20,'Pid'),(64,'Limit'),(24,'Uid'),(66,'Parent'),(47,'Gid'),(6,'Close')]
tests=''.join(f'    cmp #{op}\n    beq fast{name}\n' for op,name in order)
# read, write, seek and close have the same descriptor bound.
tests += ''.join(f'    cmp #{op}\n    beq fastClose\n' for op in (3,4,19))
arms={name:leaf(name) for _,name in order}
# A still holds the original opcode when X passes the bound check.
check = arms['Close']
assert 'ldx\t40708' in check and 'lda\t#6\n\tjmp dispatch' in check
arms['Close'] = check.replace('lda\t#6\n\tjmp dispatch','jmp dispatch')
arms['Limit']=arms['Limit'].replace('bra fastReturn','; retour direct')
# La branche de repli du dernier cas peut dépasser 127 octets.
arms['Gid']=arms['Gid'].replace('bra fastReturn','jmp fastReturn')
code=tests+'    jmp dispatch\n'+arms['Pid']+arms['Limit']+ret
code+=arms['Uid']+arms['Parent']+arms['Close']+arms['Gid']
src=base.read_text().replace('beq yield_trap','beq irqYield',1).replace('bra yield_trap','irqYield: jmp yield_trap',1)
assert src.count('\ndispatch:\n')==1
p.write_text(src.replace('\ndispatch:\n','\n'+code+'\ndispatch:\n'))
