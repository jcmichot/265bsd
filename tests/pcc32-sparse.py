"""Test compact ld32 data, trailing BSS and page alignment on a private disk."""
from pathlib import Path
import tempfile
import subprocess
import sys
import struct
import os

sys.path.insert(0, 'tools')
from installbin import Volume

v = Volume(bytearray(Path(os.getenv('TEST_IMAGE','265bsd-02718.po')).read_bytes()))
# lda #'Q', jsr emit in pccboot, lda #0, rts
code = bytes.fromhex('a951200508a90060')
# Keep the marker immediately after the 512-byte startup. A second
# marker can occur anywhere in the remaining 32256 byte span.
tests = [('gap', code.ljust(12288,b'\0') + b'123', 4000, [8,56]),
         ('zeroend', code, 31500, [8]),
         ('edge', code.ljust(2047-512,b'\0') + b'A' + bytes(4095) + b'B', 0, [8,24]),
         ('endnz', code.ljust(32255,b'\0') + b'D', 0, [8,128]),
         ('dense', code + b'\x11'*13000, 200, [8,16,24,32,40,48,56])]
for name,body,bss,_ in tests:
    syms = struct.pack('<Hc13s4sH',0,b'T',b'_main',b'N65!',1)
    obj = struct.pack('<8H',0o407,len(body),0,bss,len(syms),0,0,128)+body+syms
    v.file(2,name+'.o',obj,0o100644)

src = Path('tests/test-apple2js.cjs').read_text()
mark = "await until('','Cards: last scan');"
assert mark in src
probe = """
    for (const name of ['gap','zeroend','edge','endnz','dense']) {
        await until('ld32 -o '+name+' '+name+'.o','');
        await until('/'+name,'Q');
        assert.ok(screen().endsWith('Q# _'), screen());
    }
    fs.writeFileSync('ready.po',Buffer.from((await sp.getBinary(1)).data));
    return null;
"""
with tempfile.TemporaryDirectory() as work:
    w = Path(work)
    (w/'deps').symlink_to(Path(sys.argv[1]).resolve())
    (w/'boot.cjs').write_text(src.replace(mark,mark+probe))
    (w/'test.po').write_bytes(v.data)
    env = dict(os.environ,BANKS=sys.argv[2],MB_SLOT='1',TIMER='2',
               INIT_TEST='1',IMAGE=str(w/'test.po'))
    subprocess.run(['node','boot.cjs','--console'],cwd=w,env=env,check=True)
    ready = Volume(bytearray((w/'ready.po').read_bytes()))
    for name,body,bss,targets in tests:
        raw = ready.bytes(ready.entries(2)[name])
        count = raw[36]
        assert list(raw[37:37+count])==targets
        assert len(raw)==4112+2048*count
        assert int.from_bytes(raw[12:14],'little')==2048*count
        assert int.from_bytes(raw[4115:4117],'little')==2560+len(body)+bss
        aux = bytearray(32768)
        for i,k in enumerate(targets):
            aux[(k-8)*256:k*256]=raw[4112+i*2048:4112+(i+1)*2048]
        assert aux[512:]==body.ljust(32256,b'\0'),name
        print(name,len(raw),targets)
