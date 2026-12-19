"""Compare two native PCC builds and verify their installed V7 binaries."""
from pathlib import Path
import hashlib
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from installbin import Volume

PASSES = 'pcc pcc1 pcc2 pcc16 pccg16 pccpack pccw pccx'.split()


def read_build(directory, image):
    disk = Volume(image.read_bytes())
    commands = disk.entries(disk.entries(2)['bin'])
    if commands['cc'] != commands['pcc']:
        raise SystemExit(f'{image}: /bin/cc is not linked to /bin/pcc')
    result = {}
    for name in PASSES:
        data = (directory / (name + '.bin')).read_bytes()
        if not data or data != disk.bytes(commands[name]):
            raise SystemExit(f'{image}: installed /bin/{name} differs from build')
        result[name] = data
    return result


if __name__ == '__main__':
    if len(sys.argv) != 5:
        raise SystemExit('usage: compare-current.py dir1 disk1.po dir2 disk2.po')
    a, disk_a, b, disk_b = map(Path, sys.argv[1:])
    first = read_build(a, disk_a)
    second = read_build(b, disk_b)
    different = []
    for name in PASSES:
        # Compare complete files, including headers and bank padding.
        if first[name] != second[name]:
            different.append(name)
        else:
            data = first[name]
            print(name, len(data), hashlib.sha256(data).hexdigest(), 'IDENTICAL')
    if different:
        raise SystemExit('different binaries: ' + ', '.join(different))
