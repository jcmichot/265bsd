"""Share straight-line resident fragments within their own translation unit.
Keep ca65 local labels, stack operations and control flow in place.
"""
from pathlib import Path
import re
from collections import defaultdict

def compact(unit):
    path=Path('out/'+unit+'.s')
    lines=path.read_text().splitlines()
    active=False
    groups=defaultdict(list)
    seq=[]
    for i,line in enumerate(lines):
        if line.startswith('.segment'):
            active='"CODE"' in line
        op=' '.join(line.split())
        if not op:
            continue
        if not active or not re.fullmatch(
            r'jsr (?:_[a-zA-Z0-9_]+|common4_\d+|[a-z][a-z0-9]+)|'
            r'(?:ld[axy]|st[axyz]|cmp|cpx|cpy|ora|and|eor|adc|sbc|inc|dec) '
            r'(?:#\$[\da-fA-F]+|_\w+(?:\+\d+)?(?:,[xy])?|ptr[1-4]|tmp[1-4]|sreg|sp|\(sp\)(?:,y)?)|'
            r'tax|txa|tay|tya|inx|iny|dex|dey|clc|sec|asl|lsr',op):
            seq=[]
            continue
        seq.append((i,op))
        for n in range(2,min(len(seq),16)+1):
            groups[tuple(t for _,t in seq[-n:])].append(tuple(j for j,_ in seq[-n:]))
    def gain(body,n):
        size=sum(3 if t.startswith('jsr ') or ' _' in t else 2 if ' ' in t else 1 for t in body)
        return (n-1)*size-3*n-int(not body[-1].startswith('jsr '))
    used=set()
    out=['.segment "CODE"']
    for body,sites in sorted(groups.items(),key=lambda g:-gain(g[0],len(g[1]))):
        chosen=[]
        pending=set()
        for site in sites:
            if used.isdisjoint(site) and pending.isdisjoint(site):
                chosen.append(site)
                pending.update(site)
        if gain(body,len(chosen))<2:
            continue
        used.update(pending)
        label='compact12_'+str(len(out))
        out.append(label+':')
        out.extend('    '+op for op in body)
        if body[-1].startswith('jsr '):
            out[-1]=out[-1].replace('jsr ','jmp ')
        else:
            out.append('    rts')
        for site in chosen:
            for j in site:
                lines[j]=''
            lines[site[0]]='    jsr '+label
    path.write_text('\n'.join(lines+out)+'\n')

for unit in ('kernel','v7','process','tty','shell','clock','memory'):
    compact(unit)

# These calls use decimal radix, byte results and bounded strings respectively.
for unit, replacements in {
    'kernel':{'_utoa':'decimal12'},
    'shell':{'_utoa':'decimal12','_atoi':'parse12'},
    'process':{'_atoi':'parse12','_strncpy':'name12'},
    'v7':{'_strncat':'append12'},
}.items():
    path=Path('out/'+unit+'.s')
    text=path.read_text()
    for old,new in replacements.items():
        text,count=re.subn(r'\b'+old+r'\b',new,text)
        assert count>=2
    path.write_text(text)
