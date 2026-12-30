"""Link the cc65 network clients to the exact 0.27.39 kernel and NETLIB.

Usage from the 265bsd directory: python3 nfs3/build.py source.c out.0407
Optional arguments following out.0407 are passed directly to cl65.
"""
from pathlib import Path
import hashlib
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from aout import image
from installbin import binaries

def compile_command(src,dest,extra=()):
    # Extract the common library *before* replacing the bootstrap NFS
    # program. Never consume the previous release or the shipped disk.
    base = '265bsd-02739.po' if '-DMOUNT_DIAGNOSTICS' in extra else 'rebuilt.po'
    disk = (ROOT / base).read_bytes()
    common = dict(binaries(disk))['nfs'][16+0x2800:]
    if hashlib.sha256(common).hexdigest() != '3273f068021a057c6202964bf2d767b6fbbba65e7136901729afd8a3f30bbe30':
        raise ValueError('Unexpected NETLIB layout, check the X80 ABI')
    symbols={row.split()[2][1:]: int(row.split()[1],16)
             for row in (ROOT/'net3/out/labels').read_text().splitlines()
             if row.startswith('al ')}
    names="""emit text number counters cursor slot failed mountedNFS fs cwd init
        parseip decimal rd wr stable block word putword source dataread sethigh
        setlow api chdir65 io""".split()
    resolved=['.export _%s : absolute = $%04X'%(key,symbols['_'+key]) for key in names]
    src=Path(src).resolve()
    dest=Path(dest).resolve()
    dest.parent.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory() as work:
        d=Path(work)
        (d/'start.s').write_text('.setcpu "65C02"\n.import _client\n.segment "CODE"\njmp _client\n'+'\n'.join(resolved)+'\n')
        (d/'burst.s').write_text((ROOT/'nfs3/burst.s').read_text())
        (d/'netcmd.c').write_text(src.read_text())
        cmd=['cl65','-t','none','--cpu','65c02','-Oirs',
             '-I',str(src.parent),'-I',str(ROOT/'kernel-src'),'-I',str(ROOT/'nfs3'),
             '-C',str(ROOT/'nfs3/net.cfg'),'-m',str(dest)+'.map',
             '-Ln',str(dest)+'.labels','-o','raw',*extra,'start.s','netcmd.c','burst.s']
        subprocess.run(cmd,cwd=d,check=True)
        raw=(d/'raw').read_bytes()
        print(dest.name,len(raw),'before NETLIB')
        dest.write_bytes(image(raw.ljust(0x2800,b'\0')+common,12))

if __name__=='__main__':
    compile_command(sys.argv[1],sys.argv[2],sys.argv[3:])
