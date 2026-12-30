"""Install the idle poll and editor dispatch fixes into the pinned hybrid image."""
from pathlib import Path
import subprocess

def space(program, small):
    # The two original normal-mode switches compare A (vi0) or X (vi).
    # Insert mode already consumes printable bytes before this branch.
    data = bytearray(program)
    base, site, pad, op = (0x8000,0x15b9,0x1c6,0xc9) if small else (0x7000,0x2a42,0x1010,0xe0)
    def jump(offset):
        return b'\x4c'+(base+offset-16).to_bytes(2,'little')
    if not small:
        # LLVM dispatches normal commands through a table. Translate
        # Space before indexing it, preserving the repeat count.
        site=0x1934
        assert data[site:site+3]==bytes.fromhex('188594')
        code=bytes.fromhex('c920d002a96c188594')+jump(site+3)
        assert not any(data[pad:pad+len(code)])
        data[pad:pad+len(code)]=code
        data[site:site+3]=jump(pad)
        return bytes(data)
    assert data[site:site+5]==bytes([op,21,0xd0,3,0x4c])
    code=bytes([op,32,0xf0,4,op,21,0xd0,3])+jump(site+4)+jump(site+7)
    assert data[pad:pad+len(code)]==bytes(len(code))
    data[pad:pad+len(code)]=code
    data[site:site+3]=jump(pad)
    return bytes(data)

def install(raw):
    subprocess.run(['cl65','-t','none','-o','tmp5/idle','tools/lease-idle.s'],check=True)
    idle=Path('tmp5/idle').read_bytes()
    base=65132*512-0x8600
    assert len(idle)<=76 and raw[base+0x99b4:base+0x9a00]==bytes(76)
    assert raw[base+0x9448:base+0x944b]==bytes.fromhex('209846')
    raw[base+0x9448:base+0x944b]=bytes.fromhex('20b499')
    raw[base+0x99b4:base+0x99b4+len(idle)]=idle
