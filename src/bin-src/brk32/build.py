"""Cross-link a scheduled BRK32 application, optionally with 8 KiB overlays."""
import argparse
from pathlib import Path
import struct
import subprocess
import tempfile

here = Path(__file__).resolve().parent
parser = argparse.ArgumentParser()
parser.add_argument('-o', required=True, type=Path)
parser.add_argument('--overlays', type=int, default=0, choices=range(61))
parser.add_argument('sources', nargs='+', type=Path)
args = parser.parse_args()
def run(*cmd):
    subprocess.run(cmd, check=True)

with tempfile.TemporaryDirectory() as work:
    w = Path(work)
    cfg = (here.parent/'user.cfg').read_text().replace('start=$8000,size=$1B80',
            'start=$0800,size=$8000')
    files = []
    for i in range(args.overlays):
        file = w/f'overlay{i}'
        files.append(file)
        cfg = cfg.replace('MEMORY {',f'MEMORY {{\n W{i}: file="{file}", start=$A000,size=$2000,fill=yes;')
        cfg = cfg.replace('SEGMENTS {',f'SEGMENTS {{\n OV{i}: load=W{i},type=ro;')
    (w/'app.cfg').write_text(cfg)
    objects = []
    for i, src in enumerate([here/'start.s', *args.sources, here/'process.c', here/'heap.c']):
        obj = w/f'{i}.o'
        # cl65 writes intermediate .s beside the C input. Use a private
        # source path so concurrent builds cannot remove another pass.
        include = src.resolve().parent
        if src.suffix == '.c':
            local = w/f'unit{i}.c'
            local.write_bytes(src.read_bytes())
            src = local
        run('cl65','-t','none','--cpu','65c02','-Os','-I',include,'-I',here,'-I',here.parent,
            '-I',here.parent/'mp','-D','BRK32','-D',f'OVTEST={args.overlays}','-c','-o',obj,src)
        objects.append(obj)
    run('ld65','-C',w/'app.cfg','-o',w/'app',*objects,'none.lib')
    raw = (w/'app').read_bytes()
    chunks = (len(raw)+2047)//2048
    run('ca65','-D',f'CHUNKS={chunks}','-D',f'OVERLAYS={args.overlays}',
        here/'super.s','-o',w/'super.o')
    run('ld65','-t','none','-o',w/'super',w/'super.o')
    supervisor = (w/'super').read_bytes()
    assert len(supervisor)==4096
    payload = raw.ljust(2048*chunks,b'\0') + b''.join(f.read_bytes() for f in files)
    header = struct.pack('<8H',0o407,4096,0,512,len(payload)>>16,
                         0x8000,len(payload)&65535,1025)
    args.o.write_bytes(header+supervisor+payload)
