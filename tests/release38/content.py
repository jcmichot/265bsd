"""Audit editor binaries, manuals, aliases and unmodified distribution files."""
from pathlib import Path
import sys,hashlib
sys.path.insert(0,'tools')
from installbin import Volume
d=Volume(Path(sys.argv[1]).read_bytes())
def inode(name):
    i=2
    for part in name.split('/'):
        i=d.entries(i)[part]
    return i
def get(path):
    return d.bytes(inode(path))
for unit,app in [('vi2','vi'),('ue3','ue'),('nano','nano')]:
    content=get('bin/'+app)
    assert content==Path(unit,app).read_bytes()
    assert content[:2]==b'\x07\x01' and len(content)<=20496
    print('PASS X80',app,len(content))
for part in ['viblock','viex','vire']:
    content=get('lib/'+part)
    assert content==Path('vi2',part).read_bytes()
    print('PASS',part,len(content))
assert b'/bin/vi0\0' in get('bin/vi0')
assert inode('bin/ee')==inode('bin/ue') and d.word(d.node(inode('bin/ue'))+2)==2
assert get('usr/local/265BSD/EDITOR.TXT')==Path('docs/ascii/EDITOR.TXT').read_bytes()
for name in ['ee','ue','vi0','vi','nano']:
    assert b'0.27.38' in get('usr/man/man1/'+name+'.1')
assert not {'block','range','naread','oldregex','screen','.vi-save','.ue-page','.na-page'} & d.entries(2).keys()
print('PASS vi0 lookup, ee/ue inode, five man pages, EDITOR.TXT, clean root')
