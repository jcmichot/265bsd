"""Generate banked numeric expression code from the pinned 2.05b sources."""
from pathlib import Path
import tarfile, hashlib, re

archive = Path('contrib/bash-2.05b.tar.gz')
if hashlib.sha256(archive.read_bytes()).hexdigest() != 'ba03d412998cc54bd0b0f2d6c32100967d3137098affdc2d32e6e7c11b163fe4':
    raise ValueError('unexpected GNU sources')
with tarfile.open(archive) as tar:
    source = tar.extractfile('bash-2.05b/expr.c').read().decode('latin1')

groups = [
    ['expcomma','expcond','explor','expland','expbor','expbxor','expband'],
    ['exp5','exp4','expshift','exp3','exp2'],
    ['exppower','exp1','exp0']
]

def function(name):
    body = source.split('\n'+name+' ()\n{',1)[1].split('\n}',1)[0]
    body = body.replace('intmax_t','long').replace('int set_noeval','u8 set_noeval')
    # The standalone evaluator receives the already expanded numeric tokens.
    body = body.replace('expassign ()','expcond ()')
    if name=='exp0':
        body = '    long val=0;\n  if (curtok == MINUS)' + body.split('else if (curtok == MINUS)',1)[1]
        body = body.split('if (curtok == STR &&',1)[0] + 'readtok ();\n    }\n  else evalerror ("operand expected");\n  return val;'
    if name=='exp2':
        body = body.replace('evalerror ("division by 0");','{ if(noeval) val2=1; else evalerror ("division by 0"); }')
    if name=='exppower':
        body = body.replace('if (val2 == 0)', 'if(noeval)return 0;\n      if(val2>1024)evalerror("power limit");\n      if (val2 == 0)')
    body = body.replace('EXP_HIGHEST ()','nested()')
    for target,bank in [('exp5',1),('exppower',2)]:
        body=body.replace(target+' ()',f'bankCall({bank},{target})')
    return 'static long '+name+'(void)\n{\n'+body.strip('\n')+'\n}\n'

with Path('out/arith205.c').open('w') as out:
    print(source[:source.index('#include')].split('#if')[0], file=out)
    print(source[source.index('#define EQEQ'):source.index('#define COMMA')].rstrip(),file=out)
    print("#define COMMA ','",file=out)
    for group in groups:
        for name in group:
            print('static long '+name+'(void);',file=out)
    print(Path('bash/numeric.inc').read_text(),file=out)
    for bank,group in enumerate(groups):
        print(f'#pragma code-name ("MP{bank}")',file=out)
        for name in group:
            print(function(name),file=out)
