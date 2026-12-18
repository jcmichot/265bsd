"""Petit disque ProDOS synthétique pour le test de la deuxième unité Lua."""
from pathlib import Path
from struct import pack_into

import os
blocks=280 if os.getenv("FLOPPY140") else 64
disk=bytearray(blocks*512)
volume=2*512
disk[volume+4:volume+9]=b'\xf4DEMO'
disk[volume+34]=0xc3
disk[volume+35]=39
disk[volume+36]=13
pack_into('<HHH',disk,volume+37,1,6,blocks)
disk[6*512+1:6*512+blocks//8]=bytes([255])*(blocks//8-1)
entry=volume+4+39
disk[entry:entry+6]=b'\x15HELLO'
disk[entry+30]=0xc3
disk[entry+16]=4
pack_into('<HH',disk,entry+17,7,1)
content=b'LUA-SECOND-DRIVE\r'
disk[entry+21]=len(content)
disk[7*512:7*512+len(content)]=content
with Path('prodos.po').open('xb') as f:
    f.write(disk)
