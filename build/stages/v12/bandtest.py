"""Measure one 4 KiB call on py65 with an AUX source in disjoint RAM.
No IRQ or soft-switch latency. Apple2js verifies banking end-to-end.
"""
from pathlib import Path
import sys
from py65.devices.mpu65c02 import MPU
sys.path.insert(0,'tools')
from installbin import Volume

def run(version):
    disk=bytearray(Path(f'v{version}/V7-02739-WIP{version}.po').read_bytes())
    vol=Volume(disk)
    binary=vol.bytes(vol.entries(vol.entries(2)['lib'])['pcopy'])[16:]
    cpu=MPU()
    ram=cpu.memory
    ram[0x1000:0x7000]=disk[1026*512:1026*512+0x6000]
    ram[0x8000:0x8000+len(binary)]=binary
    pos=disk.index(bytes.fromhex('a0009e00c0a202b1709172c8'))
    ram[0xd040:0xd080]=disk[pos:pos+64]
    data=bytes((i*73+i//256)&255 for i in range(4096))
    ram[0x2000:0x3000]=data
    ram[0x80:0x82]=[0,0xbf]
    ram[0xf031:0xf033]=[254,0]
    ram[0xf003:0xf007]=[255,255,255,0]
    cpu.sp=255
    cpu.stPushWord(0x1ff)
    cpu.pc=0x9d34  # _readBand in both pcopy maps
    cpu.a,cpu.x=0x20,3
    for _ in range(50000):
        if cpu.pc==0x200:
            break
        cpu.step()
    assert cpu.pc==0x200 and cpu.sp==255
    assert bytes(ram[0xac00:0xbc00])==data
    assert ram[0x80:0x82]==[0,0xbf]
    assert ram[0xf031:0xf033]==[6,1]
    assert ram[0xf003:0xf007]==[7,0,0,1]
    print('WIP',version,'cycles',cpu.processorCycles)

for version in (11,12):
    run(version)
