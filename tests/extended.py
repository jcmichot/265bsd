"""Run one native pass build. Preserve the compiler diagnostic on failure."""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile

parser = argparse.ArgumentParser()
parser.add_argument('deps', type=Path)
parser.add_argument('unit', choices=['pcc','pcc16','pccpack','pccg16','pccw','pccx'])
parser.add_argument('--image',type=Path,help='save a new stage disk')
parser.add_argument('--boot',type=Path,default=Path('265bsd-02716.po'))
parser.add_argument('--fast-copy',action='store_true')
parser.add_argument('--assemble', action='store_true')
args = parser.parse_args()
if args.image:
    if args.image.exists():
        parser.error('stage disk exists')
    os.environ['CAPTURE_IMAGE']=str(args.image.resolve())
probe = r"""
    const name=process.env.UNIT;
    await until('cd /usr/src/x80','');
    await until('cc -S -o /tmp/test.s '+name+'.c','');
    const reply=screen().split('\n').slice(-6).join('\n');
    console.log(reply);
    if(reply.includes('pcc:') || reply.includes('cc: ')) throw Error('compilation failed');
    await until('ls -l /tmp/test.s','root');
    if(!screen().split('\n').at(-2).includes('root')) throw Error('missing assembly');
    if(process.env.ASSEMBLE==='1'){
        await until('as -o /trial.o /tmp/test.s','OBJECT BYTES');
        if(process.env.CAPTURE_IMAGE)
            fs.writeFileSync(process.env.CAPTURE_IMAGE,Buffer.from((await sp.getBinary(1)).data));
        await until('osplit /trial.o /t'+(name==='pcc'||name==='pccw'?' 7680':name==='pccx'?' 5120':name==='pccg16'?' 11200':''),'00.o ');
        const parts=screen().split('osplit ').at(-1);
        console.log(parts);
        if(parts.includes('osplit:')) throw Error('module split failed');
    }
    await until('fsck','FSCK OK');
    if(process.env.CAPTURE_IMAGE)
        fs.writeFileSync(process.env.CAPTURE_IMAGE,Buffer.from((await sp.getBinary(1)).data));
    return null;
"""
with tempfile.TemporaryDirectory() as work:
    root = Path(work)
    (root/'deps').symlink_to(args.deps.resolve())
    script = Path('tests/test-apple2js.cjs').read_text()
    # A bad RTS into zero page must fail the test promptly. Firmware
    # callbacks at $0000 through $0003 are part of the simulator.
    script=script.replace('function step(){',"""function step(){
        const pc65=cpu.getPC();
        if(active && pc65>=4 && pc65<512){
            console.log(screen());
            throw Error('invalid execution address $'+pc65.toString(16));
        }
    """)
    if args.fast_copy:
        script=script.replace('cpu.step();',Path('tests/fastcopy-current.js').read_text())
    script=script.replace("for(let i=0;i<2000;i++){","""if(chunk && chunk%50000===0)
            console.log(cmd, 'million instructions',chunk/500,'PC',cpu.getPC().toString(16),'bank changes',bankSwitches);
        for(let i=0;i<2000;i++){""")
    marker = 'if(process.env.STAGE170){'
    assert script.count(marker) == 1
    (root/'boot.cjs').write_text(script.replace(marker,'if(true){'+probe+'}'+marker))
    subprocess.run(['node','boot.cjs','--console'], cwd=root, check=True,
        env=dict(os.environ, IMAGE=str(args.boot.resolve()), BANKS='64',
                 MB_SLOT='1', TIMER='2', SELF_TEST='1', UNIT=args.unit,
                 ASSEMBLE=str(int(args.assemble))))
