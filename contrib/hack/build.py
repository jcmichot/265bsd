"""Cross-build Hack with a private copy of the shared MP1 backend."""
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tarfile
import tempfile

port = Path(__file__).resolve().parent
root = port.parents[1]
output = Path(sys.argv[1]).resolve()
output.parent.mkdir(parents=True, exist_ok=True)
data = output.parent.parent / 'hack-data'
data.mkdir(exist_ok=True)
with tarfile.open(root/'contrib/hack-1.0.3.tar.gz') as archive:
    for name in ('help', 'hh', 'data', 'rumors', 'COPYRIGHT', 'COPYRIGHT-JF'):
        member = next(m for m in archive if Path(m.name).name == name)
        (data/name).write_bytes(archive.extractfile(member).read())

with tempfile.TemporaryDirectory() as work:
    base = Path(work)
    src = base/'src'
    mp = base/'sys/gnu'
    shutil.copytree(port/'src', src)
    shutil.copytree(root/'contrib/bash/gnu', mp)
    shutil.copytree(port/'mp', mp, dirs_exist_ok=True)
    (base/'bin-src').symlink_to(root/'src/bin-src', target_is_directory=True)

    # hmsg() takes a word offset into the immutable MP1 message pages.
    pool = bytearray()
    for offset, text in json.loads((port/'messages.json').read_text()).items():
        if len(pool) != 2*int(offset) or len(text)>157:
            raise ValueError('Check hmsg reference at word '+offset)
        pool.extend(text.encode('latin1') + b'\0')
        if len(pool)%2:
            pool.append(0)
    (src/'parser.bin').write_bytes(pool)
    for name in (mp/'units').read_text().split():
        subprocess.run(['cc65','--standard','c89','-t','none','--cpu','65c02',
                        '-Os','-o',name+'.s',name],cwd=src,check=True)
    for script, flags in [('banks.py',[]), ('link.py',['--aux'])]:
        subprocess.run([sys.executable,mp/script,src,'--direct',*flags],
                       cwd=base,check=True)
    shutil.copyfile(src/'banks/aux.mp',output)
    for name in ("aux.map","functions.json"):
        shutil.copyfile(src/"banks"/name,output.parent.parent/name)
