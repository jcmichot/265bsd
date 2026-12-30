"""Pack hot straight-line cc65 operations into resident subroutines."""
import re
import json
from pathlib import Path

# Only stack-neutral primitive instructions and ordinary cc65 helpers.
# Exclude branch targets, inline operands, GNU calls and hardware SP use.
ops = set("""lda ldx ldy sta stx sty stz adc sbc cmp cpx cpy and ora eor
    clc sec iny dey tax tay txa tya inc dec inx dex asl lsr rol ror""".split())
helpers = set("""ldaxysp ldax0sp ldaxidx ldaxi staxysp stax0sp pushax
    pushwysp pusha0 decsp2 leaa0sp aslax1 tosaddax staxspidx""".split())

def pack(files, extra, budget=1130):
    profile=json.loads(Path(__file__).with_name('weights.json').read_text())
    choices=[]
    for unit,lines in files.items():
        name=None
        run=[]
        for i,line in enumerate(lines):
            if line.startswith('.proc'):
                name=line.split()[1].rstrip(':')
            if line.startswith('.endproc'):
                name=None
            fields=line.split()
            op=fields[0] if fields else ''
            if name and (op in ops or (op=='jsr' and fields[1] in helpers)):
                run.append(line)
                continue
            score=profile.get(unit+' '+str(name),0)
            accesses=sum(len(x.split())>1 and not x.split()[1].startswith('#') for x in run)
            if accesses>=5 and score and len(run)<=40:
                choices.append((score*accesses/len(run),unit,i-len(run),run))
            run=[]
    used=0
    count=0
    for _,unit,start,body in sorted(choices,reverse=True):
        cost=3*len(body)+1
        if used+cost>budget:continue
        label='nativeRun'+str(count)
        extra[unit]+='.segment "NEAR"\n'+label+':\n'+'\n'.join(body)+'\n rts\n'
        files[unit][start:start+len(body)]=[' jsr '+label]+['']*(len(body)-1)
        used+=cost
        count+=1
    print('Native runs',count,'max bytes',used)
