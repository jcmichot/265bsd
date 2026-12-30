"""Generate the 65C02 parser tables directly from the GNU distribution."""
import hashlib
from pathlib import Path
import re
import tarfile

archive = Path('contrib/bash-2.05b.tar.gz')
digest = 'ba03d412998cc54bd0b0f2d6c32100967d3137098affdc2d32e6e7c11b163fe4'
if hashlib.sha256(archive.read_bytes()).hexdigest() != digest:
    raise ValueError('Unexpected Bash 2.05b source archive')
with tarfile.open(archive) as tar:
    source = tar.extractfile('bash-2.05b/y.tab.c').read().decode('latin1')

def array(name):
    body = source.split(name + '[] =')[1].split('};')[0]
    return list(map(int, re.findall(r'-?\d+', body)))

# Keep BSD tree construction separate from GNU production numbering.
# Zero means propagate $1, 44 is the explicit unsupported-action trap.
actions = [0] * len(array('yyr1'))
for start, codes in [
    (41, [39,40,0,0,44]), (49,[54,55,44]), (55,[44,0,44]),
    (58,[45,46,47,48,49,50,123,123]),
    (76,[51,52,53,67,69,71,0,44,73,74,75,76,77]),
    (91,[78,79,80]), (95,[82,83,84,85,86]), (101,[88]),
    (104,[95,0,95]), (108,[98]), (110,[100,101,102,103,104]),
    (124,[113,0,115,116,117,118]), (132,[120,44,44,44,121])
]:
    actions[start:start+len(codes)] = codes
assert len(actions) == 140
with Path('out/grammar205.h').open('w') as out:
    print('/* GNU Bash 2.05b parse.y, see COPYING in the source tarball. */',file=out)
    for name in ('YYLAST','YYNTBASE','YYFINAL'):
        print('#define',name,re.search(r'#define\s+'+name+r'\s+(\d+)',source)[1],file=out)
    for name in ('yyr1','yyr2','yydefact','yydefgoto','yypact','yypgoto','yytable','yycheck','bsdAction'):
        data = actions if name == 'bsdAction' else array(name)
        kind = 'u8' if min(data)>=0 and max(data)<256 else 'int'
        print('static const',kind,name+'[] = {',file=out)
        for i in range(0,len(data),16):
            print(','.join(str(n) if n!=-32768 else '(-32767-1)' for n in data[i:i+16])+',',file=out)
        print('};',file=out)
