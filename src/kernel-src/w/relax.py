"""Raccourcir les sauts locaux après placement. ca65 vérifie les distances."""
from pathlib import Path
import re,subprocess
from collections import Counter

def assemble(unit):
    source=Path('out/'+unit+'.s')
    listing=source.with_suffix('.lst')
    # Les offsets restent relatifs au segment pendant ces passes.
    def scan(rows):
        proc=seg=''
        for i,row in enumerate(rows):
            text=row.strip()
            if text.startswith('.segment'):seg=text.split()[1]
            if text.startswith('.proc'):proc=text.split()[1]
            if text.startswith('.endproc'):proc=''
            if proc or (unit=='v7' and seg=='"CODE"'):
                yield i,(seg,proc),text
    counter=Counter()
    for iteration in range(6):
        subprocess.run(['ca65','-t','none','--cpu','65c02','-l',str(listing),
                        '-o',unit+'.o',str(source)],check=True)
        rows=[l for l in listing.read_text().splitlines() if re.match('^[0-9A-F]{6}r 1 ',l)]
        targets={}
        offsets={}
        for i,key,t in scan([r[24:] for r in rows]):
            pos=int(rows[i][:6],16)
            m=re.match(r'(L[0-9A-F]{4}|coreBB[0-9_]+|[a-zA-Z]+5):',t)
            if m:targets[key,m[1]]=pos
            offsets.setdefault((key,t),[]).append(pos)
        lines=source.read_text().splitlines()
        count=0
        for i,key,t in scan(lines):
            m=re.fullmatch(r'j(mp|eq|ne|cs|cc|mi|pl|vs|vc)\s+(L[0-9A-F]{4}|coreBB[0-9_]+|[a-zA-Z]+5)',t)
            if not m or (key,m[2]) not in targets:continue
            pos=offsets[key,t].pop(0)
            gap=targets[key,m[2]]-pos-2
            if -128<=gap<=127:
                op='bra' if m[1]=='mp' else 'b'+m[1]
                lines[i]='\t'+op+' '+m[2]
                counter[key[0]]+=1
                count+=1
        if not count:break
        assert iteration<5
        source.write_text('\n'.join(lines)+'\n')
    print(unit,dict(counter))
import runpy
for m in ('clock','tty','shell','memory'):
    Path('out/'+m+'.s').write_bytes(Path('ref/'+m+'.s').read_bytes())
runpy.run_path('w/prune.py')
runpy.run_path('w/tails.py')
runpy.run_path('w/share.py')
runpy.run_path('w/dedupe.py')
runpy.run_path('w/compact12.py')
for unit in 'kernel v7 process clock tty shell memory'.split():
    assemble(unit)
