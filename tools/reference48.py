"""Reproduce the verified network checkpoint and stamp the final V7 disk."""
from pathlib import Path
from hashlib import sha256
import struct
import sys
import zlib

def checked(name, digest):
    data = Path(name).read_bytes()
    if sha256(data).hexdigest() != digest:
        raise SystemExit('Incorrect input: ' + name)
    return data

if sys.argv[1] == 'network':
    # Restore the changed sectors of the tested intermediate disk. The
    # overlay builder independently verifies its hash before installation.
    base = bytearray(checked('rebuilt.po',
        '8b616701eb0c062f458bb9842a0ccc158a1c40ae108dbfca021b12439f7af780'))
    delta = zlib.decompress(Path('network.blocks.z').read_bytes())
    for sector, data in struct.iter_unpack('<H512s', delta):
        base[sector*512:(sector+1)*512] = data
    Path('265bsd-smb-ctrl.po').write_bytes(base)
elif sys.argv[1] == 'final':
    # Only update equal-width strings in the verified kernel, binaries
    # and manual headers. Do not change filesystem allocation or code.
    base = checked('265bsd-multijob.po',
        'e4d41c1dc6d3a87645e2cc9511ea737e94ea7b4de2a5bfcdbe3b694f8c474f93')
    if base.count(b'0.27.47') != 253:
        raise SystemExit('Unexpected number of version strings')
    Path('rebuilt.po').write_bytes(base.replace(b'0.27.47', b'0.27.48'))
else:
    raise SystemExit('Expected network or final')
