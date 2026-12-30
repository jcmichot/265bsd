"""Factor repeated straight-line 65C02 code in cc65's resident segment.
Only calls and register operations independent of the hardware stack are
eligible. Labels, branch targets, stack operations and overlays are barriers.
"""
import collections, re, sys
from pathlib import Path
src=Path(sys.argv[1])
lines=src.read_text().splitlines()
# Boot loads the kernel literals into the language card via EARLY.
if src.name=="kernel.s":
    lines=[line.replace('"RODATA"','"KCONST"') for line in lines]
# A subroutine may only be called while its own overlay is mapped.
# Repeat CODE so a shared sequence can itself contain a previously
# outlined call. Use line counts to give each pass distinct labels.
for segment in ("CODE","CODE","CODE","CODE","LEASE","POSIX","SH","SHX","PROC","PROC","PROC","RELOC","RELOC","DIAG","PROCEX","EXSYS","EXSYS","EXSYS","CLOCK"):
    table=[]
    resident=False
    for line in lines:
        if line.startswith('.segment'):
            resident=f'"{segment}"' in line
        ok=resident and re.match(r'^\t(?:ld[axy]|st[axyz]|jsr|inx|iny|dex|dey|ta[xy]|t[xy]a|and|ora|eor|adc|sbc|c[lp][cxy]|cmp|asl|lsr|rol|ror|inc|dec)\b',line)
        if src.name in ("xpcc2.s","xpccg16.s") and re.search(r"\b(_gen|_bind65|_sequence|_kind|_address)\b",line):ok=False
        table.append(line if ok and not re.search(r'\bL[0-9A-F]{4}\b|jmpvec|setjmp|longjmp',line) else None)
    occupied=set()
    routines=[]
    for size in range(15,1 if segment in ("CODE","PROC","EXSYS","RELOC") else 2,-1):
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
            cost=sum(1 if len(line.split())==1 else 2 if line.split()[1].startswith(('#','(','sp','ptr','tmp','sreg')) else 3 for line in code)
            if len(free)*(cost-3)<=cost+1:continue
            name="outlined"+segment+str(len(lines))+"_"+str(len(routines))
            routines.extend([name+':',*code,'\trts'])
            for i in free:
                lines[i:i+size]=['\tjsr '+name]+['']*(size-1)
                occupied.update(range(i,i+size))
    if routines:
        lines.extend([f'.segment "{segment}"',*routines])
src.write_text('\n'.join(lines)+'\n')
# The PCC generators recursively walk the syntax tree. Terminal calls in
# extracted helpers must reuse the caller's return address. Otherwise a
# single AST edge may consume several pairs of page-one stack bytes.
if src.name in ('xpcc2.s','xpccg16.s','kernel.s','v7.s','process.s','shell.s','tty.s','clock.s'):
    code=src.read_text()
    code=re.sub(r'(?m)^\tjsr\s+([_a-zA-Z0-9]+)\n(?:\n)*\trts$',r'\tjmp     \1',code)
    src.write_text(code)

# Outlining shortens some forward jumps in resident code. Resolve their
# actual offsets with ca65. Shortening a branch only reduces the distance
# of other branches crossing it. Never cross a procedure or segment.
if src.name in ('v7.s','kernel.s','process.s'):
    import subprocess
    listing=src.with_suffix('.lst')
    subprocess.run(['ca65','-t','none','--cpu','65c02','-l',str(listing),
                    '-o',str(src.with_suffix('.probe')),str(src)],check=True)
    offsets={}
    branches=[]
    proc=segment=''
    for row in listing.read_text().splitlines():
        if not re.match(r'^[0-9A-F]{6}r 1 ',row):continue
        pos=int(row[:6],16)
        text=row[24:].strip()
        if text.startswith('.segment'):segment=text.split()[1]
        if text.startswith('.proc'):proc=text.split()[1]
        if text.startswith('.endproc'):proc=''
        if segment!='"CODE"' or not proc:continue
        if re.match(r'^L[0-9A-F]{4}:',text):offsets[proc,text[:5]]=pos
        match=re.fullmatch(r'j(eq|ne|cs|cc|mi|pl|vs|vc)\s+(L[0-9A-F]{4})',text)
        if match:branches.append((proc,pos,match[2]))
    lines=src.read_text().splitlines()
    indices=[i for i,line in enumerate(lines) if re.fullmatch(
        r'\s*j(eq|ne|cs|cc|mi|pl|vs|vc)\s+L[0-9A-F]{4}',line)]
    # Match the exact subset of source lines present in the resident segment.
    active=[]
    for i,line in enumerate(lines):
        if line.startswith('.segment'):segment=line.split()[1]
        if line.startswith('.proc'):proc=line.split()[1]
        if line.startswith('.endproc'):proc=''
        if i in indices and segment=='"CODE"' and proc:active.append(i)
    assert len(active)==len(branches)
    for i,(proc,pos,label) in zip(active,branches):
        assert lines[i].endswith(label)
        dest=offsets.get((proc,label))
        if dest is not None and -128<=dest-pos-2<=127:
            lines[i]=lines[i].replace('j','b',1)
    src.write_text('\n'.join(lines)+'\n')
