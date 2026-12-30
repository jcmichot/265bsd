"""Compile once, then exercise the same binaries on fresh Apple II boots."""
import os
import subprocess
import sys
import tempfile
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from installbin import Volume

with tempfile.TemporaryDirectory() as work:
    root = Path(work)
    (root/'deps').symlink_to(Path(sys.argv[1]).resolve())
    disk = Volume(bytearray(Path('265bsd-02716.po').read_bytes()))
    for source in Path('tests/memory-current').glob('*.c'):
        disk.file(2,source.name,source.read_bytes(),0o100644)
    (root/'test.po').write_bytes(disk.data)
    script = Path('tests/test-apple2js.cjs').read_text()
    # Trace the actual ProDOS entry during each BRK 70, excluding command
    # startup, unrelated I/O and data pages in extended swap.
    trace = """
                if(pc===0x820){
                    globalThis.allocOp=cpu.read(0x9f04);
                    globalThis.allocating=true;
                    globalThis.pagesCopied=0;
                    globalThis.overlayReads=0;
                }else if(pc===0x880&&cpu.read(0x42)===1){
                    const b=cpu.read(0x46)+256*cpu.read(0x47);
                    // Optional fault at the final preload block. Even though
                    // the allocator image is complete, neither copy is usable.
                    if(b===65248 && process.env.BUILD_MEMORY!=="yes" && process.env.FAIL_PRELOAD && !globalThis.injected
                       && cpu.read(0x45)===0x76){
                        globalThis.injected=true;
                        const saved=[cpu.read(0x880),cpu.read(0x881)];
                        cpu.write(0x880,0x38); // SEC
                        cpu.write(0x881,0x60); // RTS
                        const state=cpu.getState();
                        state.a=0x27;
                        cpu.setState(state);
                        cpu.step(); cpu.step();
                        cpu.write(0x880,saved[0]); cpu.write(0x881,saved[1]);
                        console.log('Injected preload fault at block',b);
                        continue;
                    }
                    if((b>=65153&&b<65162)||(b>=65237&&b<65249))
                        globalThis.overlayReads++;
                }else if(pc===0xd067&&globalThis.allocating){
                    globalThis.pagesCopied++;
                }else if(pc>=0x8000&&pc<0x9d00&&globalThis.allocating){
                    // User code has resumed. Each RAMWorks copy is 256 bytes.
                    globalThis.allocating=false;
                    if(globalThis.allocStats)
                        allocStats.push([allocOp,overlayReads,pagesCopied]);
                }
    """
    script=script.replace('                step();',trace+'                step();',1)
    marker = "await until('','Cards: last scan');"
    assert marker in script
    probe = """
    if (process.env.BUILD_MEMORY==='yes') {
        for(const name of ['heap','large']){
            await until('cc -o '+name+' '+name+'.c','');
            console.log(screen().split('# cc').at(-1));
        }
        fs.writeFileSync('ready.po',Buffer.from((await sp.getBinary(1)).data));
    } else {
        await until('mem',nb+' AUX BANKS');
        globalThis.allocStats=[];
        await until('heap','heap passed');
        await until('large','large passed');
        assert(screen().includes(nb<4?"RAM unavailable":"RAM only OK"));
        const cached=nb>=5&&!globalThis.injected;
        if(process.env.FAIL_PRELOAD)assert.ok(globalThis.injected);
        for(const [op,reads,pages] of allocStats){
            const blocks=op>=6?20:op===3&&(reads||pages)?8:0;
            assert.equal(reads,cached?0:blocks);
            assert.equal(pages,cached?2*blocks:0);
        }
        for(const op of [0,1,2,3,4,5,6,7,8,9,10,11]){
            const rows=allocStats.filter(row=>row[0]===op);
            assert.ok(rows.length);
            console.log('op',op,'calls',rows.length,'disk blocks',
                rows.reduce((a,r)=>a+r[1],0),'RAM bytes',rows.reduce((a,r)=>a+r[2]*256,0));
        }
        assert.ok(allocStats.some(([op,r,p])=>op===3&&!r&&!p));
        assert.equal(allocStats.filter(([op,r,p])=>op===3&&(r||p)).length,1);
        globalThis.allocStats=null;
        await until("fsck","FSCK OK");
        const result=screen().split('# heap').at(-1);
        console.log(result);
        if (!result.includes({1:'disk only',4:'one frame',5:'two frames',16:'two frames',64:'36 frames'}[nb]))
            throw Error('unexpected RAM usage');
        if(nb===64){
            await until("write tiny.c 'int main(){return 0;}'","SAVED");
            await until('c4 -o tiny tiny.c','');
            assert.equal(cpu.read(0xe0f2),1);
            await until('heap','heap passed');
            assert.equal(cpu.read(0xe0f2),0);
            console.log('PASS heap after C4');
        }
    }
    return null;
"""
    (root/'boot.cjs').write_text(script.replace(marker,marker+probe))
    cases = (0,5) if os.getenv('FAIL_PRELOAD') else (0,1,4,5,16,64)
    for banks in cases:
        env = dict(os.environ, BANKS=str(banks or 64), MB_SLOT='1', TIMER='2',
                   INIT_TEST='1', BUILD_MEMORY='no' if banks else 'yes',
                   IMAGE=str(root/('ready.po' if banks else 'test.po')))
        subprocess.run(['node','boot.cjs','--console'],cwd=root,env=env,check=True,timeout=240)
        print("PASS %d KiB" % (64*(banks+1)) if banks else "PASS native cc",flush=True)
