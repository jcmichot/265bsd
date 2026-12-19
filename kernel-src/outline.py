"""Factor repeated straight-line 65C02 code in cc65's resident segment.
Only calls and register operations independent of the hardware stack are
eligible. Labels, branch targets, stack operations and overlays are barriers.
"""
import collections, re, sys
from pathlib import Path
src=Path(sys.argv[1])
lines=src.read_text().splitlines()
# A subroutine may only be called while its own overlay is mapped.
for segment in ("CODE","SH","SHX","PROC","DIAG","PROCEX","EXSYS","CLOCK"):
    table=[]
    resident=False
    for line in lines:
        if line.startswith('.segment'):
            resident=f'"{segment}"' in line
        ok=resident and re.match(r'^\t(?:ld[axy]|st[axyz]|jsr|inx|iny|dex|dey|ta[xy]|t[xy]a|and|ora|eor|adc|sbc|c[lp][cxy]|cmp|asl|lsr|rol|ror|inc|dec)\b',line)
        table.append(line if ok and not re.search(r'\bL[0-9A-F]{4}\b|jmpvec|setjmp|longjmp',line) else None)
    occupied=set()
    routines=[]
    for size in range(15,1 if segment in ("CODE","PROC") else 2,-1):
        groups=collections.defaultdict(list)
        for i in range(len(table)-size+1):
            block=tuple(table[i:i+size])
            if None not in block:
                groups[block].append(i)
        for code,locations in sorted(groups.items(),key=lambda x:-len(x[1])):
            free=[]
            for i in locations:
                if (not free or i>=free[-1]+size) and not occupied.intersection(range(i,i+size)):
                    free.append(i)
            cost=sum(3 if 'jsr' in line else 2 if ' ' in line else 1 for line in code)
            if len(free)*(cost-3)<=cost+1:continue
            name='outlined'+segment+str(len(routines))
            routines.extend([name+':',*code,'\trts'])
            for i in free:
                lines[i:i+size]=['\tjsr '+name]+['']*(size-1)
                occupied.update(range(i,i+size))
    if routines:
        lines.extend([f'.segment "{segment}"',*routines])
src.write_text('\n'.join(lines)+'\n')
