"""Audit the V7 volume independently of the installer and the emulator."""
import hashlib
from pathlib import Path
import struct
import sys

sys.path.insert(0, 'tools')
from installbin import Volume

disk = Volume(Path(sys.argv[1]).read_bytes())


def inode(path):
    number = 2
    for part in path.split('/'):
        number = disk.entries(number)[part]
    return number


def get(path):
    return disk.bytes(inode(path))


# The final hook occupies the unused space before EARLY. The offsets and
# the call sites below are pinned to this release of the kernel.
assert disk.data[0x86] == 45
base = 1026 * 512 - 0x1000
for addr, expected in [(0x538D, '4c1467'), (0x50C6, '206f68'), (0x30BC, '207b68')]:
    assert disk.data[base + addr:base + addr + 3] == bytes.fromhex(expected)
gate = disk.data[base + 0x6714:base + 0x68b3]
assert hashlib.sha256(gate).hexdigest() == 'd275ad1e54449993c97574360ae2d71d6f76c0b3464ec8f24a330fb7a2f3579d'
assert Path('boot/START.PO').read_bytes()[0x86] == 45
print('PASS network dispatcher and boot length')

# Verify the frozen inputs independently of the current editor sources.
for path, digest in {
    'bin/vi': 'c8836b0dab2085b83da5657736e2fb18343715062693bae7e980f17f6d622468',
    'bin/ue': 'f001810affd0f248286dd7412ac8ee16dfc0b6b2cdad1f94fa16490ce50a4467',
    'bin/nano': 'e04ead05b777ebebe39cf03cc95ac516acf21014515a3c61739c2bd56278d2fd',
    'lib/viblock': 'ee47900f5f190b400e645d08ca8fc42d112d03201281a92d160dfea7a687ced2',
    'lib/viex': '6d4d9b833d70fbc41e85b63bd30facf62e766be9e70061ed5b3265ce0113921b',
    'lib/vire': '6e8d6b1f40ded5011f9b3c8c93dd28a583218df351dc962e51e2604f90def8e2',
}.items():
    assert hashlib.sha256(get(path)).hexdigest() == digest, path
assert b'/bin/vi0\0' in get('bin/vi0')
assert inode('bin/ee') == inode('bin/ue')
assert disk.word(disk.node(inode('bin/ue'))+2) == 2

# A missing or silently replaced rsync must fail the release check, even
# if the rest of the clients are installed successfully.
rsync = get('bin/rsync')
assert len(rsync) == 16116
assert hashlib.sha256(rsync).hexdigest() == '2fec7c7e2ea68a72b412022c43534d3cc9de842d7b74fe2fd74de8dcb76248ac'
assert get('usr/man/man1/rsync.1') == Path('rsync/rsync.1').read_bytes()
print('PASS /bin/rsync identical to 0.27.38, 16116 bytes, man rsync')
for app in 'rsync ftp wget mount umount df smb smbprobe smbmount nfsmount netindex nfs'.split():
    path = 'bin/' + app
    assert get(path)[:2] == b'\x07\x01' and disk.word(disk.node(inode(path))) & 0o111
for reader in ('smbread', 'nfsread'):
    assert len(get('lib/' + reader)) == 16384
for name in 'ee ue vi0 vi nano mount umount df smb smbprobe smbmount nfsmount netindex nfs fstab rsync'.split():
    assert b'0.27.40' in get('usr/man/man1/' + name + '.1'), name
for text in Path('tests/release40/ascii').glob('*.TXT'):
    assert get('usr/local/265BSD/' + text.name) == text.read_bytes(), text
assert get('usr/local/265BSD/UPDATE.TXT') == Path('tests/release40/ascii/UPDATE.TXT').read_bytes()
assert not {'block', 'range', 'naread', 'oldregex', 'screen', '.vi-save', '.ue-page', '.na-page'} & disk.entries(2).keys()
print('PASS network clients, readers, manuals, aliases, ASCII guides, clean root')
