"""Instruction-level checks of the kernel and the fixed W5100 overlay."""
from pathlib import Path
from py65.devices.mpu65c02 import MPU

class Memory(list):
    """Emulate just the W5100 address and autoincrementing DATA registers."""
    address = 0
    accesses = 0
    ring = bytearray(65536)

    def __getitem__(self, k):
        if k == 0xc0a7:
            value = self.ring[self.address]
            self.address += 1
            self.accesses += 1
            return value
        return super().__getitem__(k)

    def __setitem__(self, k, v):
        if k == 0xc0a7:
            self.ring[self.address] = v
            self.address += 1
            self.accesses += 1
        elif k == 0xc0a6:
            self.address = (self.address & 0xff00) | v
        elif k == 0xc0a5:
            self.address = (self.address & 255) | v << 8
        else:
            super().__setitem__(k, v)

ram = Memory([0]*65536)
cpu = MPU(memory=ram)
image = Path('v12/V7-02739-WIP12.po').read_bytes()
ram[0x1000:0x7000] = image[1026*512:1026*512+0x6000]

def call(pc, stop=0x200):
    cpu.sp = 255
    cpu.stPushWord(0x1ff)
    cpu.pc = pc
    for _ in range(50000):
        if cpu.pc == stop:
            return
        cpu.step()
    raise AssertionError(hex(cpu.pc))

# The allocator decremented the free list before calling us. Check the
# exact values seen by the device and restoration even on failed writes.
cases = 0
for blocks in range(1,12):
    for count in range(0,13):
        for low in [*range(13),254,255]:
            ram[0x665c],ram[0x6647] = 1,blocks*2
            ram[0x68b6],ram[0xf6e9],ram[0xf887] = 0,count,low
            call(0x564b,0x2d15)
            credit = max(0,min(blocks,count,low)-1) if blocks<=10 else 0
            assert ram[0x68b6] == credit, (blocks,count,low)
            assert ram[0xf6e9] == count-credit and ram[0xf887] == low-credit
            # Return a simulated success or failure to the epilogue.
            cpu.a = cases & 1
            cpu.pc = cpu.stPopWord()+1
            while cpu.pc != 0x200:
                cpu.step()
            assert (cpu.a,ram[0xf6e9],ram[0xf887],cpu.sp)==(cases & 1,count,low,255)
            cases += 1
print(cases,'reservation cases')

ram[0xeff6]=31
for block in range(65536):
    ram[0xf8e4]=block>>8
    cpu.a=block&255
    call(0x4f7d)
    if block<1024:
        assert 64<=cpu.a<80
    else:
        slot=cpu.a
        assert 32<=slot<64 or 96<=slot<128
        cpu.a=(block&255)^(block>>8)
        call(0x4f85)
        assert cpu.a==slot
print('65536 cache mappings')

code=Path('v12/out/fixed').read_bytes()
ram[0x8520:0x8520+len(code)] = code
ram[0x58ac],ram[0x58b6],ram[0x58ba] = 0xa5,0xa6,0xa7
cases=0
for tx in (False,True):
    for offset in (0,1,77,255,256,1023,1792,2047):
        for length in (1,7,255,256,257,511,512,1024,1536,2048):
            base=0x4000 if tx else 0x6000
            address=base+offset
            data=bytes((17*i+i//64+31)&255 for i in range(length))
            buf=0x9327
            ram[0x80:0x82]=[0,0xbe]
            ram[0xbe00:0xbe04]=[buf&255,buf>>8,address&255,address>>8]
            ram[buf:buf+length]=data if tx else bytes(length)
            for i,v in enumerate(data):
                ram.ring[base+(offset+i)%2048]=0 if tx else v
            ram.accesses=0
            cpu.a,cpu.x=length&255,length>>8
            call(0x8524 if tx else 0x8520)
            assert ram.accesses==length and ram[0x80]==4
            assert bytes(ram[buf:buf+length])==data
            assert bytes(ram.ring[base+(offset+i)%2048] for i in range(length))==data
            cases+=1
print(cases,'FIFO transfers')
