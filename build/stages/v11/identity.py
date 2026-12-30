"""Report the hardware identified by the slot probe, without touching MMIO."""
from pathlib import Path
src=Path('x80')
out=Path('v11/out')
def names(classic):
    cards=(src/'cards.inc').read_text().replace('report("Uthernet CS8900A",','report(REG(0x68df)?"LANceGS":"Uthernet CS8900A",')
    (out/'cards.c').write_text(Path('v11/tools.c').read_text().replace('#include "cards.inc"',cards))
    classic('cards',out/'cards.c','-D CMD_cards',10)
    for file,name,extra in [('dmesg','dmesg','x80/time95.c'),('monitor','netstat','x80/row.s x80/wait.s')]:
        code=(src/(file+'.c')).read_text()
        label='Uthernet CS8900A' if file=='dmesg' else 'CS8900A'
        code=code.replace('"'+label+' slot "', 'REG(0x68df)?"LANceGS slot ":"'+label+' slot "')
        target=out/(file+'.c')
        target.write_text(code)
        classic(name,target,extra,10)
