"""Cycle profiler for an Apple2js boot or arbitrary queued console commands."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import tempfile

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('deps', type=Path)
parser.add_argument('image', type=Path)
parser.add_argument('commands', nargs='*', help='one argument per console line')
parser.add_argument('--banks', type=int, default=64)
parser.add_argument('--out', default='cycles.tsv', type=Path)
args = parser.parse_args()
source = Path('tests/test-apple2js.cjs').read_text()
mark = "await until('','Cards: last scan');"
# Charge the entire instruction to the mapping at opcode fetch. A store can
# change RAMRD or the selector before step() returns. Defer phase changes.
hooks = {
    # Count actual SmartPort calls separately from V7 cache hits.
    "if(quick==='bench'){": "if(true){",
    'let bank=0;': r"""
    let bank=0, fetch=-1, mapping=0, phase=0, nextPhase=0, profFirst=true;
    let seeded=false; const seedPC=Number(process.env.HACK_SRAND);
    const counts=new Float64Array(65536*(nb+1));
    const hits=new Uint32Array(counts.length);
    const reportFile=process.env.REPORT;
    const output=require('fs');
    output.writeFileSync(reportFile,'phase\tmap\tpc\tcycles\thits\n');
    function flush(){
        let text='',total=0;
        for(let i=0;i<counts.length;i++) if(counts[i]){
            const page=i>>>16;
            text+=phase+'\t'+(page?'aux'+(page-1):'main')+'\t'+
                (i&65535).toString(16).padStart(4,'0')+'\t'+counts[i]+'\t'+hits[i]+'\n';
            total+=counts[i];
        }
        output.appendFileSync(reportFile,text);
        console.log('phase',phase,total);
        console.log('io',phase,diskReads,diskWrites);
        diskReads=diskWrites=0;
        counts.fill(0); hits.fill(0);
        phase=nextPhase;
    }
    """,
    'auxTraffic++;return banks[bank].read(p,o);': """
    auxTraffic++;
    if(fetch===((p<<8)|o)){mapping=bank+1;fetch=-1;}
    return banks[bank].read(p,o);""",
    'keys.shift(); reads=0;': """
    if(keys.length){
        if(process.env.HACK_ACTIONS && phase>=2){
            // Version-specific linker map: _u, _dlevel and auxiliary LC
            // _xdnstair/_ydnstair. Fail if this fixture no longer fits.
            const levelPC=Number(process.env.HACK_LEVEL || 0x60e5);
            const player=Number(process.env.HACK_PLAYER || 0xb366);
            const ram=banks[63], lc=mmu.memD0_DF[2];
            const x=ram.read(player>>>8,player&255), y=ram.read((player+1)>>>8,(player+1)&255);
            const stair=Number(process.env.HACK_STAIRS || 0xd2bf);
            const sx=lc.read(stair>>>8,stair&255), sy=lc.read((stair+1)>>>8,(stair+1)&255);
            console.log('fixture',keys[0],x,y,sx,sy,ram.read(levelPC>>>8,levelPC&255));
            // Position the player at the generated stairs before the timed key.
            if(keys[0]===62){
                assert.deepStrictEqual([x,y,sx,sy,ram.read(levelPC>>>8,levelPC&255)],
                                       [20,12,73,14,1]);
                ram.write(player>>>8,player&255,sx);
                ram.write((player+1)>>>8,(player+1)&255,sy);
            }
        }
        if(profFirst)nextPhase++;
        profFirst=keys[0]===13;
        if(profFirst)nextPhase++;
        if(process.env.HACK_PROFILE && phase>=2){nextPhase++;console.log(screen());}
    }
    keys.shift(); reads=0;""",
    'if(pc===0x1000) active=true;\n                step();': """
                if(pc===0x1000) active=true;fetch=pc;
                mapping=0;
                const start=cpu.getCycles();
                if(!seeded && pc===seedPC && bank===63){
                    const st=cpu.getState(); seeded=true;
                    console.log("srand",st.a+256*st.x,start);
                    if(process.env.HACK_SEED){
                        const seed=Number(process.env.HACK_SEED);
                        cpu.setState({...st,a:seed&255,x:seed>>>8});
                    }
                }
                step();
                hits[mapping*65536+pc]++;
                counts[mapping*65536+pc]+=cpu.getCycles()-start;
                if(nextPhase!==phase)flush();""",
    mark: mark+r"""
    const lines=JSON.parse(process.env.LINES_JSON);
    if(process.env.HACK_PROFILE){
        const actions=process.env.HACK_ACTIONS || '.....';
        keys.push(...Buffer.from('hack -K\r'+actions+'Qy   \r'));
        await until('', 'Goodbye Knight');
        flush();
        return;
    }
    keys.push(...Buffer.from(lines.concat('echo PROFILE_END').join('\r')+'\r'));
    await until('', 'PROFILE_END');
    flush();
    console.log(screen());
    return;"""
}
for old,new in hooks.items():
    assert old in source,old
    source=source.replace(old,new,1)
with tempfile.TemporaryDirectory() as work:
    folder=Path(work)
    (folder/'deps').symlink_to(args.deps.resolve())
    (folder/'boot.cjs').write_text(source)
    subprocess.run(['node','boot.cjs','--console'],cwd=folder,check=True,timeout=900,
        env=dict(os.environ,BANKS=str(args.banks),TIMER='2',MB_SLOT='1',
                 IMAGE=str(args.image.resolve()),INIT_TEST='1',REPORT=str(args.out.resolve()),
                 LINES_JSON=json.dumps(args.commands)))
