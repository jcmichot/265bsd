from pathlib import Path
import sys, subprocess, hashlib
sys.path.insert(0,'tools')
from installbin import Volume
from aout import image
out=Path('lazy')
multi=False
v=Volume(bytearray(Path('265bsd-02748.po').read_bytes()))
if hashlib.sha256(v.data).hexdigest() != 'cc55724d0b016e6bd0291bb0772552f85b3c380ca3ab5348501fe08ce64d2fda':
    raise SystemExit('Incorrect reference disk')
lib=v.entries(2)['lib']
src=Path('lazy/build.py').read_text()
exec(src[src.index('def install('):src.index('for cs in (False,True):')])
for cs in (False,True):
 for proto in ('nfs','smb'):
    smb=proto=='smb'
    reader='c'+proto+'rdr' if cs else proto+'read'
    code=read(('tmp5/' if cs else 'v12/out/')+reader+'.c')
    if cs:code=routed(code)
    fn='u8 entry(void)' if cs else 'u8 client(void)'
    code=code.replace(fn,'#undef RECORD\n#define RECORD ((struct Record*)0xba00)\n'+fn)
    stat=code[:code.index(fn)].replace('dir ? 1 : 64','0')
    stat+=('\n#define SMB_LOOKUP\n' if smb else '')+read(out/'checkstat.inc')
    stat+=read(out/'capacity.inc')
    stat+=fn+'{'+('os=(Xapi*)0x6494;' if cs else '')+'return WANTED==0x0801 ? capacity() : lookupObject();}\n'
    overlay(('c' if cs else '')+proto+'stat',stat,cs,smb)
idx=read('net3/index.c')
overlay('netmap',idx[:idx.index('static u16 next')]+'static u8 *node;\n'+read(out/'map.inc').replace('"ranges.inc"', '"checkrange.inc"'))
checker=read('x80/tools.c')
start=checker.index('    for(slot=0;slot<MCOUNT&&!MROOT')
end=checker.index('    result=!checkVolume',start)
checker=checker[:start]+read(out/'fscheck.inc')+checker[end:]
raw=cc('fscheck',checker,'-Os -D BSD65_SOURCE_TREE -D LONG_ARGS -D FLAT_ARGS -D CMD_fsck -D ARG_END=0x9800 -C x80/x20.cfg x80/start.s SOURCE x80/lib.c',0x9800)
exe=bytearray(image(raw,4,entry=0x7000))
exe[19:22]=b'AV1'
install('fsck',bytes(exe))
# The resident mapper already reported EFBIG. Keep the error exit and
# suppress the generic fallback for that failed open only.
assert v.data[1026*512+0xe81]==0xea
exec(read(out/'expand.py'))
for name in ('dd','cksum','od','hd'):
    if name=='cksum':
        code=read(out/'checkcrc.inc')
    elif name=='dd':
        code=read(out/'ddcmd.c').replace('if(!openInput(ifile)){',
            'REG(0x1e81)=0; if(!openInput(ifile)){if(REG(0x1e81))return 1;')
    else:
        code=('#define HEXVIEW\n' if name=='hd' else '')+read('x80/od.c')
        code=code.replace('if(argc>2 || !openInput(name)){',
            'REG(0x1e81)=0; if(argc>2 || !openInput(name)){if(REG(0x1e81))return 1;')
    flags='-Os -D BSD65_SOURCE_TREE -D LONG_ARGS -C x80/x20.cfg x80/start.s SOURCE '
    flags+='lazy/extended.c' if name in ('dd','cksum') else 'x80/lib.c'
    exe=bytearray(image(cc('fix'+name,code,flags,0xbd00),4,entry=0x7000))
    exe[19:22]=b'AV1'
    install(name,bytes(exe))
# Share the open error indicator with the BRK readers and the fast cp.
def av(data):
    return data[:19]+b'AV1'+data[22:]
commands=read(out/'commands.py')
commands=commands.replace('    fd=openfd();', '*(volatile u8*)0x1e81=0;fd=openfd();')
commands=commands.replace('if(fd==255){emitError(file);',
    'if(fd==255){if(*(volatile u8*)0x1e81)leave(2);emitError(file);')
commands=commands.replace("read(out/'pcopy.inc')","read(out/'checkcopy.inc')")
exec(commands)
Path('check.po').write_bytes(v.data)
