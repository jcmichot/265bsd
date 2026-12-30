"""Rebuild one compact compiler pass from an installed BSD65 toolchain."""
from pathlib import Path
import argparse, os, subprocess, tempfile
import sys
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from installbin import Volume

parser = argparse.ArgumentParser()
parser.add_argument('deps',type=Path)
parser.add_argument('unit',choices=['front','back'])
parser.add_argument('output',type=Path)
parser.add_argument('--boot',type=Path,default=Path('265bsd-02716.po'))
args = parser.parse_args()
if args.output.exists():
    parser.error('output exists')
with tempfile.TemporaryDirectory() as work:
    root = Path(work)
    (root/'deps').symlink_to(args.deps.resolve())
    script = Path('tests/test-apple2js.cjs').read_text()
    script = script.replace('cpu.step();',Path('tests/fastcopy-current.js').read_text())
    (root/'boot.cjs').write_text(script)
    subprocess.run(['node','boot.cjs','--console'],cwd=root,check=True,
        env=dict(os.environ,BANKS='64',MB_SLOT='1',TIMER='2',SELF_TEST='1',
                 IMAGE=str(args.boot.resolve()), STAGE170=args.unit,STAGE_IMAGE=str(root/'stage.po')))
    result=Volume((root/'stage.po').read_bytes())
    args.output.write_bytes(result.bytes(result.entries(2)[args.unit]))
