"""Install selected native passes on a disposable disk, then compile and run."""
from pathlib import Path
import argparse,hashlib,os,subprocess,tempfile
import sys
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from installbin import Volume
parser=argparse.ArgumentParser()
parser.add_argument('deps',type=Path)
parser.add_argument('passes',nargs='+')
parser.add_argument('--image',type=Path)
parser.add_argument('--from-dir', type=Path, help='Use rebuilt NAME.bin files')
parser.add_argument('--fast-copy', action='store_true')
args=parser.parse_args()
v=Volume(bytearray(Path('265bsd-02716.po').read_bytes()))
commands=v.entries(2)['bin']
for name in args.passes:
    if name not in ('pcc','pcc1','pcc2','pcc16','pccg16','pccpack','pccx','pccw'):
        parser.error('unknown pass '+name)
    path=args.from_dir/(name+'.bin') if args.from_dir else Path('tests/native-current') / name
    blob=path.read_bytes()
    target=v.entries(commands)[name]
    pos=v.node(target)+2
    aliases=v.word(pos)
    if aliases>1:
        assert name=='pcc' and v.entries(commands)['cc']==target
        v.put(pos,1)
    v.file(commands,name,blob,0o101555,hashlib.sha256(v.bytes(target)).hexdigest())
    v.put(pos,aliases)
    assert v.bytes(target)==blob
    print(name,len(blob),flush=True)
if args.image:
    with args.image.open('xb') as f:f.write(v.data)
v.file(2,'jump.c',b'main(){goto done;return 1;done:puts80("JUMP PASS");return 0;}\n',0o100644)
v.file(2,'tiny.c',b'main(){puts80("CC PASS");return 0;}\n',0o100644)
probe=''
for name,source,expect in [('pcc','tiny','CC PASS'),('pccx','jump','JUMP PASS'),('pccw','/usr/src/pcc/wide','4 1 210 9')]:
    if name not in args.passes:continue
    dest='z'+name
    probe+=f"""await until('cc -o {dest} {source}.c','OBJECT BYTES');
    await until('{dest}','{expect}');
    """
probe+="await until('fsck','FSCK OK');console.log('STAGE PASS');return null;"
with tempfile.TemporaryDirectory() as work:
    root=Path(work)
    (root/'test.po').write_bytes(v.data)
    (root/'deps').symlink_to(args.deps.resolve())
    script=Path('tests/test-apple2js.cjs').read_text()
    if args.fast_copy:
        script=script.replace('cpu.step();',Path('tests/fastcopy-current.js').read_text())
    marker="await until('','Cards: last scan');"
    (root/'boot.cjs').write_text(script.replace(marker,marker+'if(true){'+probe+'}'))
    subprocess.run(['node','boot.cjs','--console'],cwd=root,check=True,
        env=dict(os.environ,BANKS='64',MB_SLOT='1',TIMER='2',INIT_TEST='1',IMAGE=str(root/'test.po')))
