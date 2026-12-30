"""Ne conserver qu'une copie des petites routines cc65 identiques.
Rejeter tout opérande qui dépendrait des symboles privés du module."""
from pathlib import Path
import re
units='kernel process v7 tty shell clock memory'.split()
files={u:Path('out/'+u+'.s').read_text() for u in units}
seen={}
aliases={}
export=set()
imports={u:set() for u in units}
pattern=re.compile(r'^(outlinedCODE\w+|tailCODE\d+|common4_\d+):\n((?:(?:[ \t]+[^\n]*|)\n)+)',re.M)
for u in units:
    for m in pattern.finditer(files[u]):
        name,body=m.groups()
        ops=tuple(' '.join(t.split()) for t in body.splitlines() if t.strip())
        if not ops or not (ops[-1]=='rts' or ops[-1].startswith('jmp ')):continue
        if any(re.search(r'[_@.:]|\bL[0-9A-F]{4}\b',op) for op in ops):continue
        key=ops
        if key not in seen:
            seen[key]=(u,name)
            continue
        owner,orig=seen[key]
        target='dedup4_'+str(list(seen).index(key))
        aliases[u,name]=target
        export.add((owner,orig,target))
        if owner!=u:imports[u].add(target)
for u in units:
    s=files[u]
    for owner,orig,target in sorted(export):
        if owner==u:s=s.replace('\n'+orig+':','\n.export '+target+'\n'+target+':\n'+orig+':')
    for (unit,name),target in aliases.items():
        if unit!=u:continue
        s=pattern.sub(lambda m:'' if m[1]==name else m[0],s)
        if name.startswith('common4_'):
            s=s.replace('.export '+name+'\n', '.export '+name+'\n'+name+' = '+target+'\n')
        else:s=re.sub(r'\b'+name+r'\b',target,s)
    for symbol in sorted(imports[u]):s+='\n.import '+symbol+'\n'
    Path('out/'+u+'.s').write_text(s)
print('Routines mutualisées',len(aliases))
