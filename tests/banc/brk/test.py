"""Install netprobe on a disposable disk, then exercise the classic BRK ABI."""
import hashlib
from pathlib import Path
import random
import subprocess
import sys
import tempfile

here = Path(__file__).resolve().parent
root = here.parent.parent
sys.path.insert(0,str(root/'tools'))
from aout import image
from installbin import install

def run(*args):
    subprocess.run(args,cwd=root,check=True)

def main(temp):
    src = root/'bin-src'
    data = random.Random(16).randbytes(16384)
    with (temp/'sample.h').open('w') as f:
        for name,part in [('first',data[:16]),('crossing',data[507:523]),('tail',data[-7:])]:
            values=','.join(str(v) for v in part)
            print(f'static const u8 {name}[]={{ {values} }};',file=f)
    run('cc65','-t','none','--cpu','65c02','-Os','-I',src,'-I',temp,
        '-o',temp/'probe.s',here/'probe.c')
    objects=[]
    for unit in (src/'start.s',here/'posix.s',temp/'probe.s'):
        target=temp/(unit.stem+'.o')
        run('ca65',unit,'-o',target)
        objects.append(target)
    layout=temp/'netprobe.brk.map'
    run('ld65','-C',src/'user.cfg','-m',layout,'-o',temp/'netprobe',*objects,'none.lib')
    program=image((temp/'netprobe').read_bytes(),1,layout)
    assert int.from_bytes(program[14:16],'little')==3
    source=Path(sys.argv[1]) if len(sys.argv)>1 else root/'265bsd-02739.po'
    disk=bytearray(source.read_bytes())
    print('Base SHA256',hashlib.sha256(disk).hexdigest(),'netprobe',len(program),'bytes, BRK flags=3',flush=True)
    install(disk,[('netprobe',program)])
    work=temp/'probe.po'
    work.write_bytes(disk)
    run(sys.executable,'banc/run.py',work,'--plan',here/'plan.json',*sys.argv[2:])

if __name__=='__main__':
    with tempfile.TemporaryDirectory() as work:
        main(Path(work))
