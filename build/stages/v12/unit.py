"""Optional py65 checks on the linked 65C02 code. Run after make.py."""
from pathlib import Path
import random
import re
from py65.devices.mpu65c02 import MPU

root = Path('v12')
disk = (root/'V7-02739-WIP12.po').read_bytes()
cpu = MPU()
ram = cpu.memory
ram[0x1000:0x7000] = disk[1026*512:1026*512+0x6000]
rng = random.Random(11)

def execute(start, stop=0x200):
    cpu.pc = start
    cpu.sp = 0xff
    cpu.stPushWord(0x1ff)
    for _ in range(60000):
        if cpu.pc == stop:
            return
        cpu.step()
    raise AssertionError(hex(cpu.pc))

# Exhaust all legal offsets of the indirect nodes, including triple.
for depth in range(3):
    ram[0x6642] = depth
    for block in range(65536):
        ram[0x663d] = block & 255
        ram[0x663e] = block >> 8
        execute(0x3f39, 0x3f57)
        assert cpu.a == (block >> (7*depth)) & 127

# Exercise partial V7 reads and writes across page boundaries.
for direction in (0,1):
    for length in range(1,513):
        offset = (512-length)//2
        src, dst = 0x6900+offset, 0x80e9
        if direction:
            src, dst = dst, src
        data = rng.randbytes(length)
        ram[0x80:0x82] = [0,0xbe]
        ram[0x6648:0x664c] = [0xe9,0x80,offset&255,offset>>8]
        ram[0x6650] = direction
        ram[0x6655:0x6657] = [length&255,length>>8]
        ram[src:src+length] = data
        ram[dst-1:dst+length+1] = [0xaa]*(length+2)
        execute(0x4222)
        assert bytes(ram[dst-1:dst+length+1]) == b'\xaa'+data+b'\xaa'
        assert ram[0x80:0x82] == [0,0xbe] and cpu.sp == 255

# Verify big-endian one's complement addition on odd and even lengths.
code = (root/'out/csget').read_bytes()
ram[0x7000:0x7000+len(code)] = code
labels = (root/'out/csget.map').read_text()
entry = int(re.search(r'_copySum\s+([0-9A-F]+)', labels)[1],16)
for length in [*range(1,260),511,512,513,1023,1024,1025,1459,1460]:
    for data in (rng.randbytes(length),b'\xff'*length):
        ram[0x80:0x82] = [0,0xbf]
        ram[0xbf00:0xbf04] = [0x33,0xa8,0x37,0xb0]
        ram[0xa833:0xa833+length] = data
        ram[0xb037:0xb037+length] = [0]*length
        cpu.a, cpu.x = length&255, length>>8
        execute(entry)
        assert bytes(ram[0xb037:0xb037+length]) == data
        total = sum(data[::2])*256 + sum(data[1::2])
        while total>>16:
            total = (total & 65535) + (total>>16)
        assert cpu.x*256+cpu.a == total, length
print('OK: 196608 indices, 1024 partial or full transfers, 534 TCP sums/copies')
