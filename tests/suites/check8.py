"""Check the compiler binaries on the finished V7 image."""
from pathlib import Path
import sys
sys.path.insert(0, 'tools')
from installbin import Volume

def volume(name):
    return Volume(bytearray(Path(name).read_bytes()))

def binary(disk, folder, name):
    return disk.bytes(disk.entries(disk.entries(2)[folder])[name])

ref = volume('265bsd-02739.po')
target = volume(sys.argv[1])
selected = {line.split()[1] for line in Path('tests/llvm8/installed').read_text().splitlines()}
assert len(selected) == 39
for line in Path('suites/installed').read_text().splitlines():
    folder, name, *_ = line.split()
    if name in selected:
        expected = Path('suites/work', name+'.bin').read_bytes()
        overlay = Path('suites/work', name+'.ov')
        if overlay.exists():
            assert binary(target, folder, overlay.name) == overlay.read_bytes()
    else:
        expected = binary(ref, folder, name)
    assert binary(target, folder, name) == expected, name
assert binary(target,'bin','cc') == binary(ref,'bin','cc')
print('PASS compiler binaries and overlays')
