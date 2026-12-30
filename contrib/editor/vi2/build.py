"""Build only the X80-20 LLVM-MOS editor, with the 2.65BSD cc65 call adapter."""
from pathlib import Path as P
from subprocess import run
from struct import pack
import shutil,re
def cmd(*args):
    run(args,check=True)
lib=P(shutil.which('mos-clang')).parent.parent/'mos-platform/common/lib'
cfg=P('../bin-src/user.cfg').read_text().replace('$20,size=$40','$80,size=$20')
P('abi.cfg').write_text(cfg.replace('$8000,size=$1B80','$7000,size=$1020'))
P('row.s').write_text(P('../x80/row.s').read_text().replace('$7240','$8080'))
# Only the fixed-width renderer is used.
row=P('row.s').read_text().replace(', _textRow','')
P('row.s').write_text(row[:row.index('; AX pointe')]+row[row.index('; 80STORE'):])
P('row.s').write_text(P('row.s').read_text().replace('_showRow:',P('cursor.s').read_text()+'\n_showRow:\n        bmi patch'))
import os
if os.getenv('RELEASE_ABI'):
    shutil.copyfile(os.environ['RELEASE_ABI'],'abi.bin')
else:
    cmd('cl65','-t','none','--cpu','65c02','-Os','-c','io.c')
    for stem in ['gate','row']:
        cmd('ca65',stem+'.s','-o',stem+'.o')
    cmd('ld65','-C','abi.cfg','-m','abi.map','-o','abi.bin','gate.o','io.o','row.o','none.lib')
cmd('mos-clang','-Oz','-fno-inline-functions','-mcpu=mos65c02','-ffreestanding','-c','editor.c','-o','editor.o')
cmd('ld.lld','--no-check-sections','-L',lib,'-T','editor.ld','-Map=editor.map','editor.o','-lcrt','-lc','-o','editor.bin')
abi=P('abi.bin').read_bytes()
# The four sections share a VMA. Extract by section, never by address.
for part in ('text','init'):
    cmd('llvm-objcopy','--dump-section','.'+part+'='+part+'.bin','editor.bin.elf','checked.elf')
core=P('text.bin').read_bytes().ljust(0x2700,b'\0')+P('init.bin').read_bytes()
raw=abi.ljust(4352,b'\0')+core
P('vi').write_bytes(pack('<8H',0o407,len(raw),0,0,0,0x7000,0,4)+raw)
print('ABI',len(abi),'LLVM',len(core),'a.out',len(raw)+16)
# The C adapter owns the first $1020 bytes. The 96-byte Ex prompt,
# video row and aligned mailbox follow, up to the LLVM entry at $8100.
assert len(abi)<=0x1020 and len(raw)<=20*1024
assert 0x0a00+2*(513+128)==0x0f02 and 0x0f02+240<=0x1000
assert re.search(r'^\s*8100\s+8100\s+\w+\s+\d+\s+engine$',P('editor.map').read_text(),re.M)

# Only one of these three read-only code sections occupies the X80 window.
for section,name in [('blocks','viblock'),('commands','viex'),('regex','vire')]:
    cmd('llvm-objcopy','--dump-section', '.'+section+'='+name,'editor.bin.elf','checked.elf')
    print(name,P(name).stat().st_size)
    assert 0<P(name).stat().st_size<=0x1400
