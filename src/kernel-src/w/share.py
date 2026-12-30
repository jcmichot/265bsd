"""Mutualiser uniquement des séquences résidentes sans branchement.
Les symboles locaux et les manipulations directes de la pile sont exclus."""
from collections import defaultdict
from pathlib import Path
import re
units='kernel process v7 tty shell clock memory'.split()
files={u:Path('out/'+u+'.s').read_text().splitlines() for u in units}
blocks=[]
for u,lines in files.items():
    active=False
    seq=[]
    for i,line in enumerate(lines):
        if line.startswith('.segment'):active='"CODE"' in line
        if not line.strip():continue
        op=' '.join(line.split())
        # Limiter les appels aux primitives de support de cc65.
        if not active or not re.fullmatch(r'jsr (?:push|pop|ld|st|tos|inc|dec|asl|asr|shl|shr|add|sub|neg|bool|mul|reg|bzero)[a-z0-9]+|(?:ld[axy]|cmp|cpx|cpy|and|ora|adc|sbc) #\$[0-9A-F]{2}|(?:ld[axy]|st[axyz]|cmp|ora|adc|sbc) (?:ptr[1-4]|tmp[1-4]|sreg|sp|\(sp\),y|\(sp\))|tax|txa|tay|tya|inx|iny|dex|dey|clc|sec',op):
            seq=[]
            continue
        seq.append((u,i,op))
        for n in range(2,min(len(seq),10)+1):
            blocks.append(seq[-n:])
groups=defaultdict(list)
for block in blocks:
    groups[tuple(t[2] for t in block)].append(block)

def size(body):
    return sum(3 if op.startswith('jsr') else 2 if ' ' in op else 1 for op in body)
def gain(body,n):
    return n*(size(body)-3)-size(body)-(0 if body[-1].startswith('jsr') else 1)
used=set()
out=['.segment "CODE"']
imports=defaultdict(set)
for body,sites in sorted(groups.items(),key=lambda g:-gain(g[0],len(g[1]))):
    chosen=[]
    pending=set()
    for block in sites:
        keys={(u,i) for u,i,_ in block}
        if not keys.intersection(used|pending):
            chosen.append(block)
            pending.update(keys)
    if gain(body,len(chosen))<2:continue
    used.update(pending)
    label='common4_'+str(len(out))
    out.extend(['.export '+label,label+':'])
    out.extend('    '+op for op in body)
    if body[-1].startswith('jsr'):out[-1]=out[-1].replace('jsr ','jmp ')
    else:out.append('    rts')
    for block in chosen:
        for u,i,_ in block:files[u][i]=''
        u,i,_=block[0]
        files[u][i]='    jsr '+label
        if u!='kernel':imports[u].add(label)
files['kernel'].extend(out)
for u,lines in files.items():
    lines.extend('.import '+x for x in sorted(imports[u]))
    Path('out/'+u+'.s').write_text('\n'.join(lines)+'\n')
