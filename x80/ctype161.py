"""Generate relocatable ASCII predicates from the actual V7 ctype table."""
from pathlib import Path
import re
root=Path('pcc65/usr')
flags={name:int(value,8) for name,value in re.findall(
    r'#define\s+(_\w)\s+(\d+)',(root/'include/ctype.h').read_text())}
flags['0']=0
source=(root/'src/libc/gen/ctype_.c').read_text()
table=[sum(flags[x] for x in item.strip().split('|'))
       for item in source.split('{')[1].split('}')[0].split(',')]
assert len(table)==129
predicates=dict(isalpha=3,isupper=1,islower=2,isdigit=4,isxdigit=68,
                isspace=8,ispunct=16,isalnum=7,isprint=23,iscntrl=32)
def generate():
    for name,mask in predicates.items():
        # Coalesce contiguous characters into intervals, no absolute loads.
        yield '.ifdef FN_'+name
        yield 'cpx #0\nbne no'
        start=None
        for c,bits in enumerate(table[1:]+[0]):
            if bits&mask:
                if start is None:
                    start=c
            elif start is not None:
                yield f'cmp #{start}\nbcc no\ncmp #{c}\nbcc yes'
                start=None
        yield 'no: lda #0\ntax\nrts\nyes: lda #1\nrts\n.endif'
    for name,low in [('toupper',97),('tolower',65)]:
        yield f'.ifdef FN_{name}\ncpx #0\nbne done'
        yield f'cmp #{low}\nbcc done\ncmp #{low+26}\nbcs done'
        yield 'eor #32\ndone: rts\n.endif'
Path('out/ctype.inc').write_text('\n'.join(generate())+'\n')
