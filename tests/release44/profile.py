"""Audit every selected pass against the frozen 0.27.47 hybrid profile."""
from pathlib import Path
import hashlib,sys
sys.path.insert(0,'tools')
from installbin import Volume

def digest(data):
    return hashlib.sha256(data).hexdigest()

def content(disk,folder,name):
    return disk.bytes(disk.entries(disk.entries(2)[folder])[name])

manifest=Path(__file__).with_name('profile.sha256')
disk=Volume(bytearray(Path(sys.argv[1]).read_bytes()))
items={}
for line in Path('suites/installed').read_text().splitlines():
    folder,name,*_=line.split()
    items[(folder,name)]=None
for name in 'cc as ld ld32 awk cksum cmp dd fgrep grep lex sed sed.ov sort strings sum uniq wc yacc find make tar'.split():
    items['bin',name]=None
for folder,name in list(items):
    if name+'.ov' in disk.entries(disk.entries(2)[folder]):
        items[folder,name+'.ov']=None
lines=[f'{digest(content(disk,d,n))}  /{d}/{n}' for d,n in sorted(items)]
if sys.argv[2:]==['--print']:
    print('\n'.join(lines))
else:
    expected=manifest.read_text().splitlines()
    assert lines==expected, sorted(set(lines)^set(expected))
    print('PASS 0.27.47 binary profile',len(lines))
