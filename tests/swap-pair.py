"""Cross-build a private BRK32 fork test and verify interleaved markers.

Run from the source root with python3 tests/swap-pair.py DEPS [AUX_COUNT ...].
Set PAIR_OVERLAY=1 to run the overlay and V7 file variant instead.
Set PAIR_POLL=1 to disable timer cards for voluntary dispatch.
Set TEST_IMAGE and TEST_SOURCE together to run against an older release.
"""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, 'tools')
from installbin import Volume

root = Path(os.getenv('TEST_SOURCE', '.')).resolve()
disk = Path(os.getenv('TEST_IMAGE', '265bsd-02716.po'))
source = Path('tests/test-apple2js.cjs').read_text()
boot = "await until('','Cards: last scan');"
assert boot in source and 'function step(){' in source
source = source.replace('function step(){', r"""
    let seenTurns = null, forkStart, forkFirst, irqOverlay, pairWrites, pairReads;
    let previousOwner, dispatchChanges;
    const polling = process.env.PAIR_POLL === '1';
    const overlays = process.env.PAIR_OVERLAY === "1";
    function step(){
        // marks.s uses BIT $9F07 without changing A or the guest image.
        if (seenTurns && !mmu.auxread && cpu.getPC()===0x880) {
            if (cpu.read(0x42) === 1) pairReads++;
            if (cpu.read(0x42) === 2) pairWrites++;
        }
        if (seenTurns && mmu.auxread) {
            const pc = cpu.getPC();
            if (polling && forkFirst && pc>=0x800 && pc<0x8800) {
                // In the extended disk supervisor, the lease slot follows
                // the six hook vectors and the base block at $8500.
                const owner=nb===1 ? main.read(0x85,0x14) : bank;
                if(previousOwner!==null && previousOwner!==owner)dispatchChanges++;
                previousOwner=owner;
            }
            if (pc >= 0x800 && pc < 0x8800 && cpu.read(pc) === 0x2c &&
                cpu.read(pc+1) === 7 && cpu.read(pc+2) === 0x9f) {
                const id = cpu.getState().a;
                if (id === 8) {
                    forkStart = cpu.getCycles();
                    pairWrites = pairReads = 0;
                } else if (id === 9 || id === 10) {
                    if (!forkFirst)
                        forkFirst = {cycles:cpu.getCycles()-forkStart,reads:pairReads,writes:pairWrites};
                } else seenTurns.push(id);
            }
        }
""", 1).replace('resume=old;entry=now;', r"""
                        if (seenTurns && old >= 0xa000 && old < 0xc000 && mmu.auxread)
                            irqOverlay++;
                        resume=old;entry=now;
""", 1).replace(boot, boot + r"""
    for (const arg of overlays ? ['overlay'] : ['small','full']) {
        previousOwner=null;
        dispatchChanges=0;
        seenTurns = [];
        forkStart = forkFirst = irqOverlay = 0;
        await until('/pair '+arg, 'PAIR OK');
        const turns = seenTurns;
        seenTurns = null;
        assert.ok(screen().endsWith('PAIR OK\n# _'), screen());
        let changes = 0;
        for (let i=1; i<turns.length; i++)
            if ((turns[i] ^ turns[i-1]) & 0x80) changes++;
        assert.ok(forkStart && forkFirst);
        if (process.env.PAIR_POLL==='1') assert.equal(irqOverlay, 0);
        else if (overlays) assert.ok(irqOverlay > 0, 'no overlay IRQ');
        console.log('PAIR',nb,arg,JSON.stringify({forkFirst,irqOverlay,turns,changes,dispatchChanges}));
        for (const base of [64,128])
            assert.deepEqual(turns.filter(x => (x & 0xc0) === base),
                             [base,base+1,base+2,base+3]);
        // Without timer IRQs the child's overlay load and V7 calls can
        // advance the parent several markers. Count actual guest returns.
        if (polling) assert.ok(dispatchChanges >= 4, 'insufficient voluntary switches');
        else assert.ok(changes >= 4, 'tasks did not interleave');
        await until('echo $?','\n0\n');
    }
    if (overlays)
        fs.writeFileSync('post.po', Buffer.from((await sp.getBinary(1)).data));
    await until('fsck','FSCK OK');
    return null;
""", 1)

with tempfile.TemporaryDirectory() as work:
    w = Path(work)
    (w/'deps').symlink_to(Path(sys.argv[1]).resolve())
    (w/'boot.cjs').write_text(source)
    brk = root/'bin-src/brk32'
    overlays = os.getenv('PAIR_OVERLAY') == '1'
    count_ov = '2' if overlays else '0'
    subprocess.run([sys.executable, brk/'build.py', '--overlays', count_ov, '-o', w/'pair',
                    Path('tests/swap-pair.c'), brk/'marks.s'], check=True)
    volume = Volume(bytearray(disk.read_bytes()))
    volume.file(2,'pair',(w/'pair').read_bytes(),0o100555)
    for count in sys.argv[2:] or ['1','3','63']:
        (w/'private.po').write_bytes(volume.data)
        env = dict(os.environ,BANKS=count,TIMER='2',MB_SLOT='1',
                   IMAGE=str(w/'private.po'),INIT_TEST='1')
        if os.getenv('PAIR_POLL') == '1':
            env.update(TIMER='0', MB_SLOT='0', MOUSE_SLOT='0')
        subprocess.run(['node','boot.cjs','--console'],cwd=w,env=env,
                       check=True,timeout=900)

        if overlays:
            after = Volume(bytearray((w/'post.po').read_bytes()))
            for name, tag in [('p.dat', 64), ('c.dat', 128)]:
                data = after.bytes(after.entries(2)[name])
                assert data == bytes((tag, tag ^ 0x33)), (name, data)
