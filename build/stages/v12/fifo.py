"""Reassemble the bounded W5100 FTP/wget FIFO against the WIP11 ABI."""
from pathlib import Path
import subprocess

def install(vol,replace):
    src=Path('v12')
    out=src/'out'
    code=(src/'burst.s').read_text().replace('.segment "CODE"','.org $8520')
    code=code.replace('.import popax, _counters, _dataread, _setlow, _sethigh','''popax=$5abb
_counters=$eff7
_dataread=$58b9
_setlow=$58b5
_sethigh=$58ab''').replace('.importzp ptr1','ptr1=$88')
    (out/'fixed.s').write_text(code)
    subprocess.run(['cl65','-t','none','-o',out/'fixed',out/'fixed.s'],check=True)
    data=(out/'fixed').read_bytes()
    assert len(data)<=224,len(data)
    for name in ('ftp','wget'):
        original=bytearray(vol.bytes(vol.entries(10)[name]))
        assert original[0x530:0x536]==data[:6]
        original[0x530:0x610]=data.ljust(224,b'\0')
        replace(10,name,original)
