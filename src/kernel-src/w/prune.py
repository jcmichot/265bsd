"""Remove orphaned cc65 outline functions after MOS substitution."""
from pathlib import Path
import re,collections
for u in 'kernel v7 process shell tty clock memory'.split():
    p=Path('out/'+u+'.s')
    s=p.read_text()
    while True:
        freq=collections.Counter(re.findall(r'\b\w+\b',s))
        def trim(m):
            if freq[m[1]]==1 and m[2].strip().splitlines()[-1].strip().split()[0] in ('jmp','rts'):
                return ''
            return m[0]
        t=re.sub(r'^(outlined(?:CODE|PROC[0-9])\w+|tailCODE\d+):\n((?:(?:[ \t]+[^\n]*|)\n)+)',trim,s,flags=re.M)
        if t==s:break
        s=t
    p.write_text(s)
    # cc65 leaves unused constant initializers. Only discard standalone
    # zero words in RODATA that have no references in the entire unit.
    freq=collections.Counter(re.findall(r'\b\w+\b',s))
    def dead(m):
        return '' if freq[m[1]]==1 and s[:m.start()].rsplit('.segment',1)[-1].strip().startswith('"RODATA"') else m[0]
    s=re.sub(r'^(L[0-9A-F]{4}):\n\s*\.word\s+\$0000\n',dead,s,flags=re.M)
    p.write_text(s)
