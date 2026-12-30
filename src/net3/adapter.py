"""Preserve the exact editor ABI and all link addresses in the X80-20 window.

The cc65 front ends in vi2/io.c, ue3/io.c and nano/io.c deliberately
reject any source > 8192. Replace this single test with the same-size
call to editorGuard. The existing directory and size checks still apply.
"""
from pathlib import Path
from struct import pack

def extend_editors(v, guard):
    files=v.entries(10)
    assert files['ue']==files['ee']
    for name,unit,pos in [('vi','vi2',0x9ea),('ue','ue3',0x96c),('nano','nano',0xa06)]:
        ino=files[name]
        abi=Path('editors/abi',unit+'.bin').read_bytes()
        original=v.bytes(ino)
        assert original[16:16+len(abi)]==abi
        # LDA low, CMP #1, LDA high, SBC #$20, BCS reject.
        address=int.from_bytes(abi[pos-7:pos-5],'little')
        old=pack('<BH2sBHB3s',0xad,address,b'\xc9\x01',0xad,address+1,0xe9,b'\x20\xb0\x71')
        assert abi[pos-8:pos+4]==old
        # LDA low, LDX high, JSR editorGuard, NOP, BCS reject.
        new=pack('<BHBHBHB',0xad,address,0xae,address+1,0x20,guard,0xea)
        data=bytearray(original)
        data[16+pos-8:16+pos+2]=new
        for index,block in enumerate(v.blocks(ino)):
            payload=data[index*512:(index+1)*512]
            v.data[512*block:512*block+len(payload)]=payload
        assert v.bytes(ino)==data and len(data)==len(original)
