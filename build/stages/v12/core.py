"""Install bounded 65C02 routines on the SHA-checked WIP11 kernel."""
from pathlib import Path
import subprocess

def patch(disk):
    base = 1026 * 512 - 4096
    def insert(addr, end, code):
        assert len(code) <= end-addr, (hex(addr), len(code))
        disk[base+addr:base+addr+len(code)] = code
    for name,start,end in [('slots',0x4b68,0x4b76),('reserve',0x564b,0x5694),('core',0x4222,0x4270),('leaf',0x3f39,0x3f55)]:
        path=Path('v12/out')/name
        subprocess.run(['cl65','-t','none','-o',path,'v12/'+name+'.s'],check=True)
        insert(start,end,path.read_bytes())
