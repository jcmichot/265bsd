"""Check every byte of the eight guest-built files against the reference set."""
import hashlib
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from installbin import Volume

directory = Path(sys.argv[1])
references = Path('tests/reference-current.sha256')
disk = Volume(Path(sys.argv[2]).read_bytes()) if len(sys.argv)>2 else None
if disk:
    commands = disk.entries(disk.entries(2)['bin'])
    if commands['cc'] != commands['pcc']:
        raise SystemExit('cc and pcc do not share an inode')
names = {'pcc','pcc1','pcc2','pcc16','pccg16','pccpack','pccx','pccw'}
for line in references.read_text().splitlines():
    expected, filename = line.split()
    name = Path(filename).stem
    names.remove(name)
    blob = (directory/filename).read_bytes()
    actual = hashlib.sha256(blob).hexdigest()
    if expected != actual:
        raise SystemExit('different executable: '+filename+' '+actual)
    if disk and disk.bytes(commands[name]) != blob:
        raise SystemExit('installation mismatch: '+name)
    print('IDENTICAL',name,len(blob),actual)
if names:
    raise SystemExit('missing references '+str(names))
