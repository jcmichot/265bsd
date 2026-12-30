"""Build the same classic BRK command sources with LLVM-MOS."""
import struct, subprocess
from pathlib import Path
w=Path('suites/work')
script=(w/'32768.ld').read_text()
ld=''.join(f'__rc{i} = {32+i};\n' for i in range(32)) + script[script.index('SECTIONS'):]
(w/'brk.ld').write_text(ld)
bridge=Path('suites/bridge.c').read_text()
(w/'decimal.h').write_text('#ifndef __ASSEMBLER__\n'+bridge[bridge.index('char *ultoa'):bridge.index('char *itoa')]+'\n#endif\n')
import sys
for name in (sys.argv[1:] or ['sum','wc']):
    src={'fgrep':'v7-findline','cmp':'v7-compare','sort':'commands'}.get(name,'v7-'+name)
    subprocess.run(['mos-common-clang','-mcpu=mos65c02','-Oz' if name not in ['sum','wc'] else '-O2','-Dutoa=ultoa','-DCMD_'+name,'-funsigned-char',
        '-D__fastcall__=','-nostdlib','-include','decimal.h','-Wl,--gc-sections,-e,start',
        '-T','brk.ld','../brk10.S','../../bin-src/'+src+'.c','-lc','-lcrt','-o',name+'.elf'],cwd=w,check=True)
    symbols=subprocess.check_output(['llvm-nm',name+'.elf'],cwd=w,text=True)
    end=int(next(s.split()[0] for s in symbols.splitlines() if s.endswith(' endImage')),16)
    subprocess.run(['llvm-objcopy','-O','binary','-j','.text',name+'.elf',name+'.raw'],cwd=w,check=True)
    raw=(w/(name+'.raw')).read_bytes()
    assert end<=0x9b80 and raw.startswith(bytes.fromhex('4c0680'))
    (w/(name+'.bin')).write_bytes(struct.pack('<8H',0o407,len(raw),0,end-32768-len(raw),0,32768,0,3)+raw)
    print(name,len(raw)+16,end)
