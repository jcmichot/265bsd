"""Generate ANSI signatures from the Lawrence 3.6 word and mark commands."""
from pathlib import Path
import re
def routine(unit,name):
    source=Path('../ue/orig/'+unit+'.c').read_text('latin1')
    start=source.index('\n'+name+'(')+1
    end=source.index('\n}',start)+2
    body=source[start:end]
    body=body.replace('(f, n)','(int f, int n)').replace('inword()\n{','inword(void)\n{')
    # Logical offsets replace the original pair (line pointer, column).
    return 'static int '+body.replace('register int    odoto;', 'Position odoto;')+'\n'
with open('commands.inc','w') as f:
    for name in ['inword','backword','forwword','upperword','lowerword','capword']:
        f.write(routine('word',name))
    for name in ['setmark','swapmark']:
        f.write(routine('basic',name))
