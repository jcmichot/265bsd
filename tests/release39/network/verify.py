"""Cross-check all release logs against one unmodified base disk."""
import hashlib
import json
from pathlib import Path
import sys

here = Path(__file__).resolve().parent
logs = Path(sys.argv[1]) if len(sys.argv)>1 else here
image = Path(sys.argv[2]) if len(sys.argv)>2 else here.parents[2]/'265bsd-02739.po'
digest = hashlib.sha256(image.read_bytes()).hexdigest()
series = {
    'mounted':14, 'mounted2m':14, 'direct':4, 'compat':0, 'extra':0, 'editor':4,
    'smb256':1, 'nfs256':1, 'large':3, 'brk':0, 'brk2m':0, 'rsync':0, 'rsync2m':0,
}
for name, copies in series.items():
    text = (logs/(name+'.log')).read_text()
    ram = 2048 if name.endswith('2m') else 128
    mark = 'Base SHA256' if name.startswith('brk') else 'Disk SHA256'
    for needle in (f'{mark} {digest}', 'uname -v => 2.65BSD 0.27.39', f' / {ram} KIB','W5100 SLOT 2'):
        if needle not in text:
            raise ValueError(f'{name}: missing {needle}')
    if 'Traceback' in text or 'AssertionError' in text:
        raise ValueError(f'{name}: test failure')
    if text.count('VERIFIED ')!=copies:
        raise ValueError(f'{name}: expected {copies} byte comparisons')
    if name not in ('editor','smb256','nfs256') and 'FSCK OK' not in text:
        raise ValueError(f'{name}: missing fsck')
    if name.startswith('rsync'):
        if text.count('PASS snapshot ')!=5:
            raise ValueError(f'{name}: missing rsync snapshot comparison')
    elif name.startswith('brk'):
        if text.count('BRK STAT OPEN FSTAT SEEK READ EOF CLOSE RO OK')<2:
            raise ValueError(f'{name}: missing BRK check')
    else:
        results=[json.loads(line[7:]) for line in text.splitlines() if line.startswith('RESULT ')]
        if not results or not all(item['cycles']>0 for item in results):
            raise ValueError(f'{name}: no response')
    print(f'PASS {name} {ram} KiB')
print('SHA256', digest)
