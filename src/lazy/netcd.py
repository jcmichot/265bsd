"""Apply the READLINE fix to a pristine cksum-bg disk, never to a live disk."""
from hashlib import sha256
from pathlib import Path
import sys

if len(sys.argv) != 3:
    sys.exit("usage: python3 src/lazy/netcd.py 265bsd-cksum-bg.po fixed.po")

disk = bytearray(Path(sys.argv[1]).read_bytes())
if sha256(disk).hexdigest() != "ee11b67e1965428f3486be1b2a396ad1ed4ad513a55ccd0fa87cdb585b9e403d":
    sys.exit("unexpected input image")

# Change only the high bytes of the assembly operands in READLINE.
base = 65132 * 512 - 0x8600
def relocate(old, new, addresses):
    for address in addresses:
        if disk[base + address] != old:
            sys.exit(f"unexpected operand at {address:04x}")
        disk[base + address] = new

relocate(0xa2, 0x9a, (0x8859, 0x8862, 0x8877))
relocate(0xa3, 0x9b, (0x86de, 0x871a, 0x873f, 0x8c20, 0x8c5a))
with open(sys.argv[2], "xb") as output:
    output.write(disk)
