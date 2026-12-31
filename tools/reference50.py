"""Stamp the verified network baseline, preserving the V7 layout."""
from hashlib import sha256
from pathlib import Path

source = Path('fast.po').read_bytes()
expected = '322c4a87acf0ccd416e616ec00084abd4925a2865506b58d73ac3266783c04f8'
if sha256(source).hexdigest() != expected or source.count(b'0.27.49') != 253:
    raise SystemExit('Unexpected network baseline')

from installbin import Volume

disk = Volume(bytearray(source.replace(b'0.27.49', b'0.27.50')))
for guide in sorted(Path('current').rglob('*')):
    if not guide.is_file():
        continue
    path = guide.relative_to('current')
    parent = 2
    parts = ('usr', 'local', '265BSD') if path.suffix == '.TXT' else path.parts[1:-1]
    for part in parts:
        parent = disk.entries(parent)[part]
    inode = disk.entries(parent)[path.name]
    old = sha256(disk.bytes(inode)).hexdigest()
    disk.file(parent, path.name, guide.read_bytes(), disk.word(disk.node(inode)), known=old)
    (Path('.') / path).write_bytes(guide.read_bytes())
Path('reference.po').write_bytes(disk.data)
