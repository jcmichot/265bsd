from strings import fold
"""Partition cc65 assembly into MP1 windows without changing the C data ABI.

A function pointer is a 16-bit index in the callback table. Direct calls
carry both the bank and the linker address. Local cross-window branches
are tail transfers, so a loop does not consume any hardware stack.
"""
from pathlib import Path
import re
import subprocess
import sys
import json

root=Path(sys.argv[1]).resolve()
out=root/'banks'
out.mkdir(exist_ok=True)
units=(Path(__file__).parent/'units').read_text().split()
# The kernel trap stays resident. Ordinary C wrappers can execute from
# the same MP1 window as their GNU callers, including after a fork.
here=Path(__file__).resolve().parent
for name in (here/'adapters').read_text().split():
    unit='bsd_'+name
    subprocess.run(['cc65','-t','none','--cpu','65c02','-I',here,'-Os',*(['-D','GNU_DELIVERY','-D','GNU_TTY'] if name!='signals.c' else []),
                    '-o',root/(unit+'.s'),here/name],check=True)
    units.append(unit)
files={n:(root/(n.replace('/','_')+'.s')).read_text().splitlines() for n in units}
from native import split, native_calls, resident
extra=split(files)
from runs import pack
pack(files,extra)
proc=re.compile(r'^\.proc\s+(\w+):')
opline=re.compile(r'^(?:(\w+):)?\s*([a-z]+)\s*(.*)$')
branch={'eq':'ne','ne':'eq','cs':'cc','cc':'cs','mi':'pl','pl':'mi','vc':'vs','vs':'vc'}
functions={}
public={}
chunks=[]
by_file={}
for unit,lines in files.items():
    exported={s.split()[1] for s in lines if s.strip().startswith('.export')}
    local=by_file[unit]={}
    for line in lines:
        match=proc.match(line)
        if not match:continue
        name=match[1]
        serial=len(functions)
        functions[serial]=(unit,name)
        local[name]=serial
        if name in exported:
            if name in public:raise ValueError('duplicate '+name)
            public[name]=serial

def target(unit,name):
    return by_file[unit].get(name,public.get(name))

def instruction(line):
    m=opline.match(line.split(';')[0])
    if not m:return None
    return m[1],m[2],m[3].strip()

direct='--direct' in sys.argv
if direct:
    sys.path.insert(0,str(here.parents[1]/'bin-src/mp'))
    from direct import encode,vectors
    # Only skip sorting the initial, host-sorted table. Replacements
    # installed by enable still use GNU's normal sorting path.
    common=files['builtins/common.c']
    pos=next(i for i,s in enumerate(common) if s.startswith('.proc') and '_initialize_shell_builtins:' in s)
    pos=next(i for i in range(pos,len(common)) if common[i].strip().startswith('lda') and '_shell_builtins' in common[i])
    common[pos:pos]=[' lda _shell_builtins',' cmp #<(_static_shell_builtins)',' jne Lready230',
                     ' lda _shell_builtins+1',' cmp #>(_static_shell_builtins)',' jne Lready230',' rts','Lready230:']
    table_names=vectors(files,public)
    # Use the final six bytes for a single vector storing AX into ptr1.
    assert table_names[-2:] == ['stx regsave+1','sta regsave']
    table_names[-2:] = ['store_pair','reserved_pair']
    # One more gate can load a local pointer and save it without
    # switching out of the guest data bank in between.
    assert table_names[19]=='pushwidx'
    table_names[19]='load_pair'
    for lines in files.values():
        for i in range(len(lines)-1):
            if (lines[i].split()==['sta','ptr1'] and
                    lines[i+1].split()==['stx','ptr1+1']):
                lines[i],lines[i+1]=' jsr store_pair',''
                if i and lines[i-1].split()==['jsr','ldaxysp']:
                    lines[i-1],lines[i]=' jsr load_pair',''
    from fuse import optimize
    optimize(files,table_names)
    (out/'vectors.json').write_text(json.dumps(table_names))

def weight(unit,op,arg):
    if direct:
        if op+' '+arg in table_names:return 3
        if op[0] in 'bj' and op[1:] in branch:return 12 if unit=='y.tab.c' else 6
        if op in ('jsr','jmp','bra'):
            if arg.startswith('L') or target(unit,arg)!=None:return 10
            return 3 if op=='jsr' and arg in table_names else 6
        if op=='rts':return 3
        if op in ('pha','pla','phx','plx','phy','ply','php','plp'):return 4
        if not arg or arg=='a':return 1
        return 2 if arg.startswith('#') else (5 if arg.startswith(('(', 'ptr','tmp','regsave','regbank','sreg','sp')) else 6)
    # Upper bounds after long branch expansion, including the gate.
    if op[0] in 'bj' and op[1:] in branch:return 9
    if op in ('jsr','jmp','bra'):
        if arg.startswith('L') or target(unit,arg)!=None:return 7
        return 3
    if not arg or arg=='a':return 1
    if arg.startswith(('#','(')):return 2
    return 3

# Keep each function together whenever it fits. A segment transition
# may be needed inside a function, even between compare and branch.
mapping={}
starts={}
labels={}
for unit,lines in files.items():
    current=None
    code=False
    for i,line in enumerate(lines):
        match=proc.match(line)
        if match:
            current=target(unit,match[1])
            starts[current]=len(chunks)
            chunks.append([12 if direct else 7,current])
        if line.startswith('.endproc'):current=None
        if line.startswith('.segment'):code='"CODE"' in line
        if current is None or not code:continue
        ins=instruction(line)
        if ins:
            label,op,arg=ins
            size=weight(unit,op,arg)
            if chunks[-1][0]+size>(1984 if direct else 2048):chunks.append([12 if direct else 7,current])
            chunks[-1][0]+=size
            mapping[unit,i]=len(chunks)-1
            if label:labels[current,label]=len(chunks)-1
        elif line.endswith(':') and not match:
            labels[current,line[:-1]]=len(chunks)-1
            mapping[unit,i]=len(chunks)-1
space=[]
banks={}
# Cluster hot entry points first, then fill holes with cold fragments.
# The profile is keyed by source name and function, never by link address.
hot=json.loads((here/'hot.json').read_text()) if direct else {}
# Add direct caller/callee affinity to the recorded interactive profile.
# Keep the best hot neighbours together before filling holes.
from collections import Counter, defaultdict
edges = defaultdict(Counter)
if direct:
    for (unit, line), block in mapping.items():
        ins = instruction(files[unit][line])
        if not ins or ins[1] not in ('jsr','jmp'):
            continue
        dest = target(unit,ins[2])
        if dest is None or starts[dest] == block:
            continue
        other = starts[dest]
        edges[block][other] += 1
        edges[other][block] += 1

    # Weight actual consecutive entries above static call adjacency.
    ids = {" ".join(pair): starts[k] for k,pair in functions.items()}
    for pair,frequency in json.loads((here/'pairs.json').read_text()).items():
        left,right = pair.split('|')
        if left in ids and right in ids:
            a,b = ids[left],ids[right]
            edges[a][b] += 16*frequency
            edges[b][a] += 16*frequency
            for key in (left,right):
                hot[key] = hot.get(key,0) + frequency*100

def priority(i):
    size,fn=chunks[i]
    score=hot.get(" ".join(functions[fn]),0) if starts[fn]==i else 0
    return -score,-size
for index in sorted(range(len(chunks)),key=priority):
    need=chunks[index][0]
    bank=next((k for k,n in enumerate(space) if n>=need),len(space))
    if bank==len(space):space.append(1984 if direct else 2048)
    if direct and priority(index)[0] < 0:
        votes = Counter()
        for other, weight in edges[index].items():
            if other in banks and space[banks[other]] >= need:
                votes[banks[other]] += weight * (1-priority(other)[0])
        if votes:
            bank = votes.most_common(1)[0][0]
    space[bank]-=need
    banks[index]=bank

def far(bank,label,call=False,home=False):
    if direct and not home:
        return [' jsr $9b09',' jsr '+('mp_call' if call else 'mp_jump'),f' .word {bank},{label}']
    return [' jsr '+('mp_call' if call else 'mp_jump'),f' .word {bank},{label}']

def render(unit,lines):
    current=None
    code=False
    block=None
    for i,line in enumerate(lines):
        # MP1 owns startup and argv. Do not pull in none/crt0.s.
        if line.strip().startswith(".forceimport") and line.split()[-1] in ("__STARTUP__","initmainargs"):continue
        match=proc.match(line)
        if match:
            name=match[1]
            current=target(unit,name)
            block=starts[current]
            # A routine called directly by none.lib must have a real
            # address. Keep its tiny ABI entry point resident.
            if unit.startswith('bsd_') and name in ('_read','_write','_close','_open','_lseek','_clock_gettime','_unlink','_entry','_exit','_getenv','_signal','_raise'):
                yield '.segment "CODE"'
                yield name+':'
                yield from far(banks[block],f'G{current}',True,True)
                yield ' rts'
            else:
                yield f'{name} := ${0xd000+current:04x}'
            yield f'.segment "MP{banks[block]}"'
            yield f'.export G{current}'
            yield f'.proc G{current}: near'
            continue
        if line.startswith('.endproc'):current=None
        if line.startswith('.segment'):
            code='"CODE"' in line
            if code:
                if current is not None:yield f'.segment "MP{banks[block]}"'
                continue
        if (unit,i) not in mapping:
            yield line
            continue
        new=mapping[unit,i]
        if new!=block:
            block=new
            yield from far(banks[block],f'part{block}')
            yield f'.segment "MP{banks[block]}"'
            yield f'part{block}:'
        ins=instruction(line)
        if not ins:
            yield line
            continue
        label,op,arg=ins
        if label:yield label+':'
        cond=op[0] in 'bj' and op[1:] in branch
        if cond or op in ('jsr','jmp','bra'):
            index=target(unit,arg)
            if op=="jsr" and arg in resident and index is not None:
                yield from encode("jsr","local"+arg,table_names)
                continue
            dest=labels.get((current,arg))
            if index!=None:
                dest=starts[index]
                arg=f'G{index}'
            if arg in ('jmpvec','callax'):
                arg='mp_vec' if arg=='jmpvec' else 'mp_ax'
            # Even a local callee can tail-transfer to another window.
            if dest is not None and (op=='jsr' or banks[dest]!=banks[block]):
                if cond:yield ' b'+branch[op[1:]]+' :+'
                yield from far(banks[dest],arg,op=='jsr')
                if cond:yield ':'
                continue
            if direct and cond and dest is None:
                # cc65 can branch directly to a resident epilogue.
                yield ' b'+branch[op[1:]]+' :+'
                yield from encode('jmp',arg,table_names)
                yield ':'
                continue
            if cond:op='j'+op[1:]
            if op=='bra':op='jmp'
            if dest is not None:
                yield ' '+op+' '+arg
                continue
        if direct:
            if op+' '+arg in ('sta regsave','stx regsave+1'):
                yield ' jsr $9b0c'
                yield ' '+op+' '+arg
            else:
                yield from encode(op,arg,table_names)
        else:
            yield ' '+op+' '+arg

for unit,lines in files.items():
    name=unit.replace('/','_')
    src=out/(name+'.s')
    src.write_text(fold('\n'.join(render(unit,lines))+'\n')+native_calls(unit,extra[unit],target,starts,banks))
    subprocess.run(['ca65','--cpu','65c02',src,'-o',out/(name+'.o')],check=True)
table=[(unit,name,banks[starts[k]],f'G{k}') for k,(unit,name) in functions.items()]
(out/'functions.json').write_text(json.dumps(table,indent=1))
(out/'layout.json').write_text(json.dumps(dict(banks=len(space),chunks=len(chunks),functions=len(table))))
print(len(table),'functions,',len(chunks),'fragments,',len(space),'banks')
