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

# The installed editors differ from the original three X80 programs only
# in each ten-byte inode check, which now calls editorGuard at $6890.
for unit, app, offset in [('vi2', 'vi', 0x9ea), ('ue3', 'ue', 0x96c), ('nano', 'nano', 0xa06)]:
    content = get('bin/' + app)
    source = Path(unit, app).read_bytes()
    pos = 16 + offset - 8
    assert content[:2] == b'\x07\x01' and len(content) <= 20496
    assert source[:pos] == content[:pos] and source[pos+10:] == content[pos+10:]
    address = int.from_bytes(source[pos+1:pos+3], 'little')
    assert content[pos:pos+10] == struct.pack('<BHBHBHB', 0xad, address, 0xae, address+1, 0x20, 0x6890, 0xea)
    print('PASS X80', app, len(content))
for part in ['viblock', 'viex', 'vire']:
    assert get('lib/' + part) == Path('vi2', part).read_bytes()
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
    assert b'0.27.39' in get('usr/man/man1/' + name + '.1'), name
for text in Path('docs/ascii').glob('*.TXT'):
    assert get('usr/local/265BSD/' + text.name) == text.read_bytes(), text
assert get('usr/local/265BSD/UPDATE.TXT') == Path('docs/UPDATE.md').read_bytes()
assert not {'block', 'range', 'naread', 'oldregex', 'screen', '.vi-save', '.ue-page', '.na-page'} & disk.entries(2).keys()
print('PASS network clients, readers, manuals, aliases, ASCII guides, clean root')
