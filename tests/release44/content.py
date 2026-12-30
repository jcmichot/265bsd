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

# Verify the editor command dispatch and inode guards.
# The guarded inode check calls editorGuard at $6890.
for unit, app, offset in [('vi2', 'vi', 0x9ea), ('ue3', 'ue', 0x96c), ('nano', 'nano', 0xa06)]:
    content = get('bin/' + app)
    source = Path(unit, app).read_bytes()
    if app=="vi":
        expected=bytearray(source)
        expected[0x1934:0x1937]=bytes.fromhex("4c0080")
        expected[0x1010:0x101c]=bytes.fromhex("c920d002a96c1885944c2789")
        source=bytes(expected)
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
for app in ('csrsync','csftp','ftcp','rtcp'):
    assert len(get('lib/'+app))>4096
rsync = get('lib/wrsync')
assert len(rsync) == 16162
assert hashlib.sha256(rsync).hexdigest() == '606954f8a3b029989095ca2ee84f80d2ad11fc47d070642813c3c09c9bfa6144'
assert get('usr/man/man1/rsync.1') == Path('rootfs/usr/man/man1/rsync.1').read_bytes().replace(b'0.27.40',b'0.27.47')
print('PASS /lib/wrsync rebuilt with indirect register protection, 16162 bytes, man rsync')
for app in 'rsync ftp wget mount umount df smb smbprobe smbmount nfsmount netindex nfs'.split():
    path = 'bin/' + app
    assert get(path)[:2] == b'\x07\x01' and disk.word(disk.node(inode(path))) & 0o111
for reader in ('smbread', 'nfsread'):
    assert len(get('lib/' + reader)) == 16384
for name in 'ee ue vi0 vi nano mount umount df smb smbprobe smbmount nfsmount netindex nfs fstab rsync'.split():
    assert b'0.27.47' in get('usr/man/man1/' + name + '.1'), name
for text in Path('docs/ascii').glob('*.TXT'):
    assert get('usr/local/265BSD/' + text.name) == text.read_bytes(), text
assert b'System overview' in get('usr/local/265BSD/UPDATE.TXT')
assert not {'block', 'range', 'naread', 'oldregex', 'screen', '.vi-save', '.ue-page', '.na-page'} & disk.entries(2).keys()
print('PASS network clients, readers, manuals, aliases, ASCII guides, clean root')

# The technical guide describes behavior independently of release history.
import re
for guide in [Path('README.md'), *Path('docs').rglob('*.md'), *Path('docs/ascii').glob('*.TXT')]:
    text = Path(guide).read_text().replace(chr(92), '')
    if guide == Path('docs/RELEASE.md'):
        # The release comparison explicitly names its two endpoints.
        assert '0.27.49' in text and '0.25' in text
        text = text.replace('0.27.49', '').replace('0.25', '')
    if guide == Path('README.md'):
        # The download link and the MAME instructions name the shipped disk.
        disk_name = '265bsd-02749.po'
        assert 'HEAD/' + disk_name + ')' in text
        assert '## Booting' not in text and '## Source tree' not in text
        text = text.replace(disk_name, '')
        # Load averages in a captured uptime line are decimal numbers.
        text = re.sub(r'(?m)(load averages: )[0-9.]+, [0-9.]+, [0-9.]+$', r'\1', text)
    assert not re.search(r'(?i)\b(?:WIP\s*\d+|(?<![.])0\.\d+|265bsd-\d+|2\.65BSD\s+v?\d+\.)', text), guide
print('PASS independent technical guides')

from aout import image
assert get('etc/motd') == Path('rootfs/etc/motd').read_bytes()
expected_getty = bytearray(image(Path('tmp5/getty.raw').read_bytes(), 4))
expected_getty[19:22] = b'AV1'
assert get('bin/getty') == expected_getty
print('PASS console login and MOTD')

expected_router = bytearray(image(Path('tmp5/router.raw').read_bytes(), 68))
expected_router[19:22] = b'AV1'
assert get('lib/csrt') == expected_router

# Compare every installed example with its corresponding source.
example_dir = 'usr/local/f77'
samples = disk.entries(inode(example_dir))
assert {'README', 'hello.f', 'matrix.f', 'features.f'} <= samples.keys()
for filename in samples.keys() - {'.', '..'}:
    folder = 'examples' if filename in ('README', 'hello.f') else 'tests'
    assert get(example_dir + '/' + filename) == Path('contrib/f77', folder, filename).read_bytes()
print('PASS Fortran example sources')

# Compiler rules and tables are private support files, never root entries.
assert not any(name.startswith('f77') for name in disk.entries(2))
for name in ('f77.mk', 'f77b.mk', 'f77o.mk', 'f77xf.mk', 'f77bf.mk',
             'f77of.mk', 'f77math.tbl', 'f77.tbl'):
    folder = 'runtime' if name.endswith('.mk') else 'artifacts'
    assert get('lib/' + name) == Path('contrib/f77', folder, name).read_bytes()
print('PASS Fortran rules and tables in /lib')
assert "bootlogo.rle" not in disk.entries(2)
assert get("etc/bootlogo.rle") == Path("tools/logo/assets/LOGO.DHR.rle").read_bytes()
assert get("etc/rc").splitlines()[0] == b"/bin/cards -boot"
expected_cards = bytearray(image(Path("tmp5/cards.raw").read_bytes(), 4))
expected_cards[19:22] = b"AV1"
assert get("bin/cards") == expected_cards
print("PASS boot inventory and logo")

# Every executable in a command directory must have a usable man entry.
index = get('usr/man/man1/index.1').decode('ascii').split()
for folder in ('bin', 'usr/bin', 'usr/local/bin', 'etc'):
    for name, number in disk.entries(inode(folder)).items():
        mode = disk.word(disk.node(number))
        if mode & 0xf000 == 0x8000 and mode & 0o111:
            assert len(name) <= 12 and name in index, name
            assert get('usr/man/man1/' + name + '.1').strip(), name
assert b'man -k' in get('etc/motd')
print('PASS command manuals and index')
assert b'/.ed-save\0' in get('bin/ed')
assert b'/tmp/.vi-save\0' not in get('bin/ed')
# The startup capability is attached to a.out payloads, not filenames.
for name in "cat echo sum wc ls file du cksum strings sha1 sha256 nm od hd".split():
    payload = get("bin/" + name)
    assert payload[16] == 0x4c and payload[19:22] == b"AV1", name
for name in ("time", "nice"):
    assert get("bin/" + name)[19:22] == b"AVW"
assert get('bin/c89')[19:22] == b'AV1'
assert get('bin/sh')[16:16+0x2a00] == disk.data[65090*512:65111*512]
assert get('bin/sh')[16+0x2a00:] == disk.data[65142*512:65153*512]
print("PASS shell copies and extended argument adapters")
assert get("bin/ifconfig") == get("bin/dhcp") == image(Path("tmp5/netconf.raw").read_bytes(), 4)
assert get("lib/dhcp")[14] == 12
assert get("etc/rc.conf") == Path("rootfs/etc/rc.conf").read_bytes()
assert disk.data[base+0x654c:base+0x6558] == bytes(12)
for topic in ("dhcp", "ifconfig", "dns", "nslookup"):
    page = "usr/man/man1/" + topic + ".1"
    assert get(page) == (Path("rootfs") / page).read_bytes()
print("PASS network startup, lease client and manuals")

# Check the network applications, not just their directory names.
icmp = image(Path('tmp5/ping.raw').read_bytes(),4,entry=0x7000)
assert get('bin/ping')==image(Path('tmp5/pingloop.raw').read_bytes(),4,entry=0x7000)
for command in ('traceroute','arp'):
    assert get('bin/'+command)==icmp
for command in ('route','netstat'):
    assert get('bin/'+command)==get('bin/ifconfig')
assert b'ifconfig_default="DHCP"' in get('etc/rc.conf').splitlines()
assert get('lib/sessions')==image(Path('tmp5/sessions.raw').read_bytes(),4,entry=0x7000)
print('PASS ICMP, ARP, TCP sessions, route table and DHCP default')
