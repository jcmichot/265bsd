"""Reconstruct every MP1 page from the installed Hack sector hints."""
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from installbin import Volume


def hack(image):
    volume = Volume(Path(image).read_bytes())
    inode = 2
    for name in ('usr', 'local', 'bin', 'hack'):
        inode = volume.entries(inode)[name]
    return volume.bytes(inode)


data = hack(sys.argv[1])
payload = data[4112:]
assert len(payload) % 2048 == 0
count = len(payload) // 2048
assert 32 <= count <= 220
short = 0
for bank in range(count):
    hint = data[16 + 0xa24 + bank]
    assert hint in (0, 128, 160, 192, 224)
    used = 2048 if not hint else 496 + ((hint & 96) << 4)
    start = bank * 2048
    page = payload[start:start + 2048]
    assert page[:used].ljust(2048, b'\0') == page, bank
    short += bool(hint)
print(f'{count} pages verified, {short} zero suffixes')
