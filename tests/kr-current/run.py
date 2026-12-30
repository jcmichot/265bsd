"""One private BSD65 disk and a fresh CPU per K&R compatibility probe."""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[2] / "tools"))
from installbin import Volume

parser = argparse.ArgumentParser()
parser.add_argument('deps',type=Path)
parser.add_argument('cases',nargs='*')
parser.add_argument('--image',type=Path,default=Path('265bsd-02734.po'))
parser.add_argument('--banks', choices=('1','3','7','15','31','63','64'), default='64', help='Apple II auxiliary banks')
parser.add_argument('--cases-dir',type=Path, default=Path(__file__).parent)
parser.add_argument('--full-copy',action='store_true')
args=parser.parse_args()
here=args.cases_dir
cases=args.cases or sorted(p.stem for p in here.glob('*.c'))
script=Path('tests/test-apple2js.cjs').read_text()
if not args.full_copy:
    script=script.replace('cpu.step();',Path('tests/fastcopy-current.js').read_text())
marker="await until('','Cards: last scan');"
assert marker in script
probe=r"""
    if(true){
        const before=cpu.getCycles();
        await until('cc -o check kr.c','');
        const built=cpu.getCycles();
        const build=screen().split('# cc -o check kr.c').at(-1);
        console.log('BUILD',build.trim());
        if(!build.includes('OBJECT BYTES')||/\b(as|ld|cc|pcc):/.test(build))
            throw Error('build failed');
        await until('check','');
        console.log('CYCLES',built-before,cpu.getCycles()-built);
        const output=screen().split('# check\n').at(-1).split('\n# _')[0].trim();
        console.log('OUTPUT',output);
        if(output!==(process.env.EXPECT||'KROK'))throw Error('wrong result');
        return null;
    }
"""
script=script.replace(marker,marker+probe).replace('300000:80000','9000000:80000')
failed=[]
for case in cases:
    disk=Volume(bytearray(args.image.read_bytes()))
    disk.file(2,'kr.c',(here/(case+'.c')).read_bytes(),0o100644)
    with tempfile.TemporaryDirectory() as work:
        root=Path(work)
        (root/'deps').symlink_to(args.deps.resolve())
        (root/'boot.cjs').write_text(script)
        (root/'test.po').write_bytes(disk.data)
        expected='stack overflow\nKROK' if case=='overflow' else 'KROK'
        env=dict(os.environ,EXPECT=expected,BANKS=args.banks,MB_SLOT='1',TIMER='2',INIT_TEST='1',IMAGE=str(root/'test.po'))
        try:
            result=subprocess.run(['node','boot.cjs','--console'],cwd=root,env=env,
                stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,timeout=1200)
            print(result.stdout.strip())
            ok=result.returncode==0 and 'OUTPUT '+expected in result.stdout
        except subprocess.TimeoutExpired:
            print('Host timeout')
            ok=False
        print('PASS' if ok else 'FAIL',case,flush=True)
        if not ok:failed.append(case)
raise SystemExit(bool(failed))
