"""Install the scheduled K&R executables after host a.out conversion."""
from pathlib import Path
import struct

for name in ('basename', 'dirname', 'echo'):
    data = bytearray(Path('bin-src/native', name).read_bytes())
    magic, text, init, bss, symbols, entry, reloc, flags = struct.unpack_from('<8H', data)
    assert (magic, entry, symbols, reloc, flags) == (0o407, 0x8000, 0, 0, 0)
    assert len(data) == 16 + text + init and text + init + bss <= 7040
    assert data[16] == 0x20 and data[19:22] == b'\x4c\x06\x03'
    # Fixed origin, private argument page, BRK write and exit only.
    # No monitor callbacks or relocation trailer in these three programs.
    struct.pack_into('<H', data, 14, 3)
    Path('out/bin', name).write_bytes(data)
