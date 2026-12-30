"""Fusionner les fins de fonctions identiques sans ajouter de JSR.
Ne jamais couper un bloc à travers une étiquette ni changer de segment.
"""
from pathlib import Path
import re,collections
for unit in 'kernel v7 process shell clock tty memory'.split():
    p=Path('out/'+unit+'.s')
    lines=re.sub(r'(?m)^(L[0-9A-F]{4}:)[ \t]+',r'\1\n\t',p.read_text()).splitlines()
    for seg in ('CODE','PROC','SH'):
        endings=[]
        seq=[]
        active=False
        for i,line in enumerate(lines):
            if line.startswith('.segment'):active='"'+seg+'"' in line
            if not line.strip():continue
            if not active or not re.fullmatch(r'\s+(?:ld[axy]|st[axyz]|jsr|jmp|inx|iny|dex|dey|ta[xy]|t[xy]a|and|ora|eor|adc|sbc|clc|sec|cmp|asl|lsr|rol|ror|inc|dec|rts)(?:\s+[#()\w,+$<>-]+)?',line) or re.search(r'\b(?:L[0-9A-F]{4}|LBB\w+|localBB\w+)\b',line):
                seq=[]
                continue
            seq.append(i)
            if line.split()[0] in ('jmp','rts'):
                endings.append(seq)
                seq=[]
        used=set()
        shared=[]
        for n in range(10,1,-1):
            groups=collections.defaultdict(list)
            for e in endings:
                if len(e)>=n and e[-1] not in used:
                    groups[tuple(' '.join(lines[j].split()) for j in e[-n:])].append(e[-n:])
            for body,sites in groups.items():
                cost=sum(1 if ' ' not in x else 3 if x.startswith(('jsr ','jmp ')) else 2 for x in body)
                if (len(sites)-1)*cost<=3*len(sites):continue
                label='tail'+seg+str(len(shared))
                shared.extend([label+':',*['    '+x for x in body]])
                for site in sites:
                    used.add(site[-1])
                    for j in site:lines[j]=''
                    lines[site[0]]='    jmp '+label
        if shared:lines.extend(['.segment "'+seg+'"',*shared])
    p.write_text('\n'.join(lines)+'\n')
