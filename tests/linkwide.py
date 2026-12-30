"""Submit already assembled objects to bld on a disposable BSD65 disk."""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile
import sys
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from installbin import Volume

parser = argparse.ArgumentParser()
parser.add_argument('deps',type=Path)
parser.add_argument('unit',choices=['front','back','pcc16','pccg16','pccpack','pcc','pccx','pccw'])
parser.add_argument('stage',type=Path)
parser.add_argument('--boot',type=Path,default=Path('265bsd-02716.po'))
parser.add_argument('output',type=Path)
args = parser.parse_args()
if args.output.exists():
    parser.error('output exists')
v = Volume(bytearray(args.boot.read_bytes()))
stage = Volume(args.stage.read_bytes())
directory = stage.entries(2)
parts = []
while True:
    name = ({'front':'f','back':'b'}.get(args.unit,'t')) + '%02d.o' % len(parts)
    if name not in directory:
        break
    v.file(2,name,stage.bytes(directory[name]),0o100644)
    parts.append(name)
if len(parts)<2:
    raise SystemExit('missing modules')
plan = Path('pcc65',args.unit+'.gl').read_bytes()
v.file(2,'plan',plan,0o100644)
probe = r"""
    let modules=process.env.MODULES;
    if(process.env.WIDE_FRONT==='1'){
        // Keep the scanner's two pages at $bc00 free while reading source.
        await until('osplit t00.o r 11000','r01.o');
        modules=modules.replace('t00.o','r00.o r01.o');
        await until('osplit t03.o q 9000','q01.o');
        modules=modules.replace('t03.o','q00.o q01.o');
    }
    await until((process.env.PARSER==='1'?'bld -p':'bld -o')+' stage -g plan '+modules+' -lc','BANKS '+modules.split(' ').length);
    await until('file stage','RAMWorks');
    await until('fsck','FSCK OK');
    fs.writeFileSync(process.env.OUT,Buffer.from((await sp.getBinary(1)).data));
    return null;
"""
with tempfile.TemporaryDirectory() as work:
    root = Path(work)
    (root/'test.po').write_bytes(v.data)
    (root/'deps').symlink_to(args.deps.resolve())
    script = Path('tests/test-apple2js.cjs').read_text()
    marker = 'if(process.env.PCC_TEST){'
    assert script.count(marker)==1
    (root/'boot.cjs').write_text(script.replace(marker,'if(true){'+probe+'}'+marker))
    subprocess.run(['node','boot.cjs','--console'],cwd=root,check=True,
        env=dict(os.environ,BANKS='64',MB_SLOT='1',TIMER='2',MODULES=' '.join(parts),PARSER=str(int(args.unit not in ('pccg16','pccw','back','front'))),
                 IMAGE=str(root/'test.po'),WIDE_FRONT=str(int(args.unit=='pcc16')),OUT=str(root/'stage.po')))
    result=Volume((root/'stage.po').read_bytes())
    args.output.write_bytes(result.bytes(result.entries(2)['stage']))
