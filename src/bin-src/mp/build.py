"""Cross-link a scheduled 65C02 process with up to 4095 code banks."""
import argparse
from pathlib import Path
from struct import pack
import subprocess
import tempfile

here = Path(__file__).resolve().parent
parser = argparse.ArgumentParser()
parser.add_argument('-o', type=Path, required=True)
parser.add_argument('--banks', type=int, required=True)
parser.add_argument('sources', type=Path, nargs='+')
args = parser.parse_args()
if not 1 <= args.banks <= 4095:
    parser.error('expected 1..4095 banks')
cfg = (here.parent/'user.cfg').read_text().replace('size=$1B80','size=$1000,fill=yes')
for i in range(args.banks):
    if i:
        cfg = cfg.replace("SEGMENTS {",f"SEGMENTS {{\n R{i:03d}: load=W{i},type=ro,optional=yes;")
    cfg = cfg.replace('MEMORY {',f'MEMORY {{\n W{i}: file="bank{i}",start=$9000,size=$800,fill=yes;')
    cfg = cfg.replace('SEGMENTS {',f'SEGMENTS {{\n MP{i}: load=W{i},type=ro,optional=yes;')
with tempfile.TemporaryDirectory() as work:
    tmp = Path(work)
    (tmp/'mp.cfg').write_text(cfg)
    objects = []
    from native import compile_unit
    direct=all(s.suffix=='.c' for s in args.sources)
    support=[here/'native.s'] if direct else []
    for i,src in enumerate([here/'start.s',*support,*args.sources]):
        if src.suffix == ".o":
            objects.append(str(src.resolve()))
            continue
        obj = f'unit{i}.o'
        if direct:
            if src.suffix=='.c':
                compile_unit(src.resolve(),tmp/obj,['-I',here.parent,'-I',here], 'MP')
            else:
                subprocess.run(['ca65','--cpu','65c02','-D','SCHEDULED','-D','NATIVE_WINDOWS',src,'-o',tmp/obj],check=True)
            objects.append(obj)
            continue
        subprocess.run(['cl65' ,'-t','none','--cpu','65c02','-Os','-I',src.resolve().parent,'-I',here.parent,
                        '-I',here,'-c','-o',obj,src.resolve()],cwd=tmp,check=True)
        objects.append(obj)
    subprocess.run(['ld65','-C','mp.cfg','-o','resident',*objects,'none.lib'],cwd=tmp,check=True)
    data = (tmp/'resident').read_bytes()
    banks = b''.join((tmp/f'bank{i}').read_bytes() for i in range(args.banks))
    assert len(data)==4096 and data[3:6]==b'MP1' and len(banks)==2048*args.banks
    header = pack('<8H',0o407,4096,0,512,len(banks)>>16,0x8000,len(banks)&65535,1025)
    args.o.write_bytes(header+data+banks)
