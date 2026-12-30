"""Cross-link a 2.65BSD MB1 foreground command from C or ca65 units."""
import hashlib, argparse, subprocess, tempfile
from pathlib import Path
from struct import pack

here=Path(__file__).resolve().parent
x80=here.parent
parser=argparse.ArgumentParser()
parser.add_argument('-o',type=Path,required=True)
parser.add_argument('--modules',type=int,required=True)
parser.add_argument('--cache',type=int,help='number of code frames to reserve')
parser.add_argument('--data-kib',type=int,required=True)
parser.add_argument('sources',type=Path,nargs='+')
args=parser.parse_args()
flags=["-D","BSD65_SOURCE_TREE"] if (x80.parent/"kernel-src").is_dir() else []
# By default only one code frame is mandatory. The loader can expand
# the cache after reserving the requested number of data frames.
adaptive=args.cache is None and args.modules>0
cache=1 if adaptive else (args.cache or 0)
if not 0<=cache<=args.modules or (args.modules and not cache):
    parser.error('specify at least one cache frame for a module')
frames=cache+(args.data_kib+3)//4
if args.data_kib<0 or not 0<=args.modules<=1024 or not 1<=frames<=61:
    parser.error('require 1..61 total frames, including 0..1024 modules')
minimum=frames+2+(frames>6)
with tempfile.TemporaryDirectory() as work:
    tmp=Path(work)
    cfg=(x80/'x.cfg').read_text().replace('size=$4000','size=$3000')
    regions=[]
    segments=[]
    for i in range(args.modules):
        regions.append(f' W{i}: file="m{i}",start=$1000,size=$1000;')
        segments.append(f' MB{i}: load=W{i},type=ro;')
    cfg=cfg.replace('MEMORY {','MEMORY {\n'+'\n'.join(regions))
    cfg=cfg.replace('SEGMENTS {','SEGMENTS {\n'+'\n'.join(segments))
    (tmp/'mb.cfg').write_text(cfg)
    import sys
    mp=x80.parent/'bin-src/mp'
    sys.path.insert(0,str(mp))
    from native import compile_unit
    subprocess.run(['ca65','--cpu','65c02',mp/'native.s','-o',tmp/'native.o'],check=True)
    objects=['native.o']
    for i,src in enumerate([here/'start.s',here/'mb.c',x80/'lib.c',*args.sources]):
        obj=f'unit{i}.o'
        if i>=3 and src.suffix=='.c':
            compile_unit(src.resolve(),tmp/obj,[*flags,'-I',x80,'-I',here], 'MB')
            objects.append(obj)
            continue
        subprocess.run(['cl65' ,'-t','none','--cpu','65c02','-Os',*flags,'-I',x80,'-I',here,
                        '-c','-o',obj,src.resolve()],cwd=tmp,check=True)
        objects.append(obj)
    subprocess.run(['ld65','-C','mb.cfg','-o','resident',*objects,'none.lib'],cwd=tmp,check=True)
    data=bytearray((tmp/'resident').read_bytes().ljust(12288,b'\0'))
    assert len(data)==12288 and data[3:6]==b'MB1'
    data[6:8]=bytes([minimum,cache])
    if adaptive:
        data[22]=128+(args.data_kib+3)//4
    data[10:12]=pack('<H',args.modules)
    payload=bytearray()
    for i in range(args.modules):
        module=(tmp/f'm{i}').read_bytes()
        if not 0<len(module)<=4096:raise ValueError(f'empty or oversized MB{i}')
        payload+=module.ljust(4096,b'\0')
    if args.modules>12:
        # Keep each V7 file below 64 KiB. Bind the filenames to this build.
        stem='mb'+hashlib.sha256(payload).hexdigest()[:8]
        data[12:22]=stem.encode()
        for i in range(0,args.modules,8):
            (args.o.parent/(stem+('%02x'%(i//8)))).write_bytes(payload[i*4096:(i+8)*4096])
        payload.clear()
    data+=payload
    header=pack('<8H',0o407,12288,0,0,0,0x8000,len(payload),1028)
    args.o.write_bytes(header+data)
