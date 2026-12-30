"""Install V7 network clients on a freshly built, ABI-checked hybrid disk."""
from hashlib import sha256
from pathlib import Path
import struct
import subprocess
import sys

sys.path.insert(0, 'tools')
from installbin import binaries, install, Volume
from adapter import extend_editors

OUT = Path('net3/out')
REFERENCE = Path('tests/release39')
KERNEL = 1026 * 512
GATE = 0x6714
SAVED_REGISTERS = 0x68C0


def symbols(path):
    """Import absolute ld65 symbols, removing their leading dot."""
    values = {}
    for line in path.read_text().splitlines():
        fields = line.split()
        if fields and fields[0] == 'al':
            values[fields[2][1:]] = int(fields[1], 16)
    return values


def build_gate(image):
    # The kernel is linked first. The overlay shares its RAM layout and
    # must stay clear of both BSS and the saved zero-page registers.
    if b'2.65BSD 0.27.39 APPLE2E' not in image[KERNEL:1075*512]:
        raise ValueError('Expected the freshly linked 0.27.39 kernel')
    if (OUT/'labels').read_bytes() != (REFERENCE/'labels').read_bytes():
        raise ValueError('Kernel layout changed, recheck the network ABI')
    kernel = symbols(OUT/'labels')
    names = ('_readSecondary _mountedPro _cached _cache _second _disk '
             '_readOnly _inodeAddress _decodeVolume _cursor sp').split()
    (OUT/'symbols.inc').write_text(''.join(f'{key} = ${kernel[key]:04x}\n' for key in names))
    subprocess.run([
        'cl65', '-t', 'none', '--cpu', '65c02', '--start-addr', hex(GATE),
        '--asm-include-dir', str(OUT), '-Ln', str(OUT/'hooks'),
        '-o', str(OUT/'gate'), 'net3/gate.s',
    ], check=True)
    code = (OUT/'gate').read_bytes()
    if kernel['__BSS_RUN__'] + kernel['__BSS_SIZE__'] > GATE or GATE + len(code) > SAVED_REGISTERS:
        raise ValueError('Network gate overlaps kernel data')
    print('Network gate', len(code), 'bytes')
    return code, symbols(OUT/'hooks')


def patch_kernel(image, code, hooks):
    # EARLY begins at block 1071. Only the unused end of the preceding
    # 45 sectors is available. The initial loader reads 43 sectors.
    start = KERNEL - 0x1000
    if image[0x86] != 43 or any(image[start+GATE:1071*512]):
        raise ValueError('Kernel boot length or gate area changed')
    image[0x86] = 45
    image[start+GATE:start+GATE+len(code)] = code
    sites = [
        (0x538D, '4c4c2c', 0x4C, 'routeBlock'),
        (0x50C6, 'aec665', 0x20, 'caseMode'),
        (0x30BC, '209254', 0x20, 'accessInode'),
    ]
    for address, original, op, name in sites:
        pos = start + address
        if image[pos:pos+3] != bytes.fromhex(original):
            raise ValueError(f'Kernel call site mismatch for {name}')
        image[pos:pos+3] = struct.pack('<BH', op, hooks[name])


def main():
    image = bytearray(Path('rebuilt.po').read_bytes())
    code, hooks = build_gate(image)
    patch_kernel(image, code, hooks)
    groups = {
        'mnt3': 'mount umount df',
        'net3': 'smbmount nfsmount netindex smb smbprobe',
        'nfs3': 'nfs',
    }
    programs = [(name, Path(folder, 'out', name).read_bytes())
                for folder, names in groups.items() for name in names.split()]
    old = {name: sha256(data).hexdigest() for name, data in binaries(image)}
    install(image, programs, old=old)
    volume = Volume(image)
    extend_editors(volume, hooks['editorGuard'])
    # Each protocol reader occupies exactly one 16 KiB overlay.
    lib = volume.entries(2)['lib']
    for name in ('smbread', 'nfsread'):
        raw = (OUT/name).read_bytes()[16:]
        if not 0 < len(raw) <= 16384:
            raise ValueError(f'Bad overlay size for {name}')
        volume.file(lib, name, raw.ljust(16384, b'\0'), 0o100444)
    final = dict(binaries(image))
    for name, data in programs:
        if final[name] != data:
            raise ValueError(f'Failed to install /bin/{name}')
    for name in ('rsync', 'ftp', 'wget'):
        if sha256(final[name]).hexdigest() != old[name]:
            raise ValueError(f'Unexpected change to /bin/{name}')
    # The build script checks this copy with fsck before replacing rebuilt.po.
    (OUT/'network.po').write_bytes(image)


if __name__ == '__main__':
    main()
