"""Install bounded 65C02 routines on the SHA-checked WIP10 kernel."""
from pathlib import Path
import subprocess

def patch(disk):
    base = 1026 * 512 - 4096
    def insert(addr, end, code):
        assert len(code) <= end-addr, (hex(addr), len(code))
        disk[base+addr:base+addr+len(code)] = code
    for name,start,end in [('core',0x4222,0x4270),('leaf',0x3f39,0x3f55)]:
        path=Path('v11/out')/name
        subprocess.run(['cl65','-t','none','-o',path,'v11/'+name+'.s'],check=True)
        insert(start,end,path.read_bytes())
    # Mix bit 5 as well as bit 6 into the small direct-mapped cache.
    # Both lookup and invalidation use this instruction. Full tags stay intact.
    assert disk[base+0x4f91:base+0x4f93] == b'\x89\x40'
    insert(0x4f92,0x4f93,b'\x60')
