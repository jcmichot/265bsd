"""Link two independent LLVM-MOS images around the original sed state."""
from pathlib import Path
import subprocess
w=Path('suites/work')
folder=w/'x80/sed'
# The state is addressed identically regardless of LLVM global reordering.
source=Path('x80/sed/sed.h').read_text()
a=source.index('#pragma bss-name(push')
b=source.index('#define vol',a)
state=source[source.index('static Rep ptrspace'):source.index('#pragma bss-name(pop)')].replace('static ','')
fields='ptrspace respace tlno files nflag fileCount'.split()
header=source[:a].replace('../abi.h','../lib.h')+'struct SedState {\n'+state+'};\n'
header+='_Static_assert(sizeof(struct SedState)<=3072,"sed state overflow");\n'
header+=''.join('#define '+key+' (((struct SedState*)0xb400)->'+key+')\n' for key in fields)
header+=source[b:]
# Reuse the declarations of the generated X80 ABI bridge.
def adapt(s):
    for f in 'find size read write create unlink truncate put print block'.split():
        for prefix in ('vol','os'):
            s=s.replace(prefix+'->'+f+'(','gate_'+f+'(')
    return s
(folder/'sed.h').write_text(adapt(header))
h=folder/'compiler.h'
h.write_text(h.read_text().replace('u16 runner,readfn;','extern u16 runner,readfn;'))
gate=Path('suites/gate.S').read_text()
gate=gate.replace(' sta os\n',' sta sedApi\n stx sedApi+1\n sta os\n')
gate=gate.replace(' pla\n ldx #0\n rts',' pla\n'+Path('suites/sed11.S').read_text(),1)
(w/'sedgate.S').write_text(gate)
for n in (0,1):
    unit='sed'+str(n)
    s=Path('x80/sed',unit+'.c').read_text()
    if not n:
        s=s.replace('/lib/sedrun','/bin/sed.ov').replace('0x3300','0x2c00')
        s+='\nint program(int ac,char **av){memset((void*)0xb400,0,3072);return prepare(os);}\n'
        s='#include <string.h>\n'+s
    else:s+='\nint program(int ac,char **av){return run();}\n'
    (folder/(unit+'.c')).write_text(adapt(s))
    ld=(w/'28672.ld').read_text()
    if n:ld=ld.replace('0x7000','0x7100')
    (w/(unit+'.ld')).write_text(ld)
    cmd=['mos-common-clang','-mcpu=mos65c02','-Oz','-fno-inline-functions','-std=gnu11','-funsigned-char','-D__fastcall__=','-Ix80','-Iout','-DRAW_ARGS','-Wno-unknown-pragmas','-nostdlib','-Wl,--gc-sections,-e,start,--mllvm=-enable-machine-outliner=always,--mllvm=-machine-outliner-reruns=4','-T',unit+'.ld','../gate.S' if n else 'sedgate.S','bridge.c','x80/lib.c','x80/sed/'+unit+'.c','-lc','-lcrt','-o',unit+'.elf']
    subprocess.run(cmd,cwd=w,check=True)
    symbols=subprocess.check_output(['llvm-nm',unit+'.elf'],cwd=w,text=True)
    end=int(next(s.split()[0] for s in symbols.splitlines() if s.endswith(' endImage')),16)
    subprocess.run(['llvm-objcopy','-O','binary','-j','.text',unit+'.elf',unit+'.raw'],cwd=w,check=True)
    raw=(w/(unit+'.raw')).read_bytes()
    print(unit,len(raw),hex(end),0xb400-end)
    assert end<=0xb400
    if n:assert len(raw)<=0x2c00
    if n:(w/'sed.ov').write_bytes(raw.ljust(0x2c00,b'\0'))
    else:
        import sys
        sys.path.insert(0,'tools')
        from aout import image
        (w/'sed.bin').write_bytes(image(raw,4,entry=0x7000))
