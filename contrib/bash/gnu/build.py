"""Cross-compile the full GNU translation units, separate from the console adapter."""
from pathlib import Path
import hashlib
import os
import subprocess
import sys
import tarfile
import tempfile

here = Path(__file__).resolve().parent
archive = here.parents[1] / 'contrib/bash-2.05b.tar.gz'
digest = 'ba03d412998cc54bd0b0f2d6c32100967d3137098affdc2d32e6e7c11b163fe4'
if hashlib.sha256(archive.read_bytes()).hexdigest() != digest:
    raise SystemExit('GNU source checksum mismatch')
out = Path(sys.argv[1] if len(sys.argv)>1 else 'out/gnu205').resolve()
out.mkdir(parents=True,exist_ok=True)
units = (here/'units').read_text().split()
def run(*cmd, cwd=None, log=None):
    subprocess.run(cmd, check=True, cwd=cwd, stdout=log, stderr=log)

with tempfile.TemporaryDirectory() as work:
    with tarfile.open(archive) as tar:
        tar.extractall(work,filter='data')
    src=Path(work)/'bash-2.05b'
    tools=src/'gen'
    tools.mkdir()
    (tools/'config.h').write_bytes((here/'host.h').read_bytes())
    # Both generators run on the host. No host configuration enters cc65.
    for name in ('mksyntax','builtins/mkbuiltins'):
        run(os.getenv('HOSTCC','cc'),'-std=gnu89','-Igen','-I.','-Iinclude','-Ilib',
            name+'.c','-o',name,cwd=src)
    run('./mksyntax','-o','syntax.c',cwd=src)
    builtins=src/'builtins'
    run('sh',here/'builtins.sh',cwd=builtins)
    for name in units:
        if name.startswith('builtins/') and (src/name).with_suffix('.def').exists():
            run('./mkbuiltins','-D','.',Path(name).with_suffix('.def').name,cwd=builtins)
    run(sys.executable,here/'convert.py',cwd=src)
    run(sys.executable,here/'pages.py',out/'parser.bin',cwd=src)
    run(sys.executable,here/'cold.py',out/'parser.bin',here/'units',cwd=src)
    helpdir=out/'help'
    helpdir.mkdir(exist_ok=True)
    for f in (builtins/'helpfiles').iterdir():
        (helpdir/f.name).write_bytes(f.read_bytes())
    failures=[]
    for name in units:
        base=out/name.replace('/','_')
        with Path(str(base)+'.log').open('w') as log:
            try:
                run('cc65','-t','none','--cpu','65c02','-Os','-D','HAVE_CONFIG_H',
                    '-I',here,'-I','.','-I','include','-I','lib','-I','lib/readline',
                    '-I','builtins','-o',str(base)+'.s',name,cwd=src,log=log)
                run('ca65','-t','none','--cpu','65c02',str(base)+'.s','-o',str(base)+'.o',cwd=src,log=log)
            except subprocess.CalledProcessError:
                failures.append(name)
    print(len(units)-len(failures),'of',len(units),'65C02 units assembled')
    if failures:
        raise SystemExit('Failed: '+', '.join(failures))
