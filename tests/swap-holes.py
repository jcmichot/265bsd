"""Verify BRK32 sparse sectors and execve on private Apple2js images.

Run from the source root with python3 tests/swap-holes.py DEPS [AUX_COUNT ...].
"""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, "tools")
from installbin import Volume


observer = r"""
    let checking = false;
    const events = [], owners = new Map();
    function checkArena(id) {
        const want = new Uint8Array(2048);
        if (id === 1 || id === 2) want[2047] = 0x5d;
        else if (id !== 3) {
            // End markers 4 and 5 still belong to the sixth iteration.
            const tag = id === 4 ? 0x85 : id === 5 ? 0x45 : id & ~8;
            const child = tag >= 0x80;
            if (!owners.has(child)) owners.set(child,bank);
            assert.equal(owners.get(child),bank,'changed arena ownership');
            const offsets = [0, 0x2ff, 0x500, 0x7ff];
            for (let i=0; i<4; i++)
                if ((i+tag+Number(child))%2) want[offsets[i]]=tag;
        }
        for (let i=0; i<want.length; i++) {
            const actual = cpu.read(0x8000+i);
            if (actual !== want[i])
                assert.fail('marker '+id+' at $'+(0x8000+i).toString(16)+
                            ' expected '+want[i]+' got '+actual);
        }
        events.push(id);
    }
    function step(){
        // Inspect the guest's active AUX bank at marks.s BIT $9F07.
        if (checking && mmu.auxread) {
            const pc = cpu.getPC();
            if (pc >= 0x800 && pc < 0x8000 && cpu.read(pc) === 0x2c &&
                cpu.read(pc+1) === 7 && cpu.read(pc+2) === 0x9f)
                checkArena(cpu.getState().a);
        }
"""
run = r"""
    checking = true;
    await until('/holes','HOLES OK');
    checking = false;
    assert.ok(screen().endsWith('HOLES OK\n# _'), screen());
    assert.deepEqual(events.filter(x=>x<6).sort(),[1,2,3,4,5]);
    for (const base of [64,128]) {
        const expected = [];
        for (let i=0; i<6; i++) expected.push(base+i,base+i+8);
        assert.deepEqual(events.filter(x=>(x&0xc0)===base),expected);
    }
    assert.equal(new Set(owners.values()).size,nb===1 ? 1 : 2);
    const turns = events.filter(x=>x>=64 && !(x&8));
    const changes = turns.filter((x,i)=>i && ((x^turns[i-1])&0x80)).length;
    assert.ok(changes>=4,'processes did not alternate on the CPU');
    await until('echo $?','\n0\n');
    await until('fsck','FSCK OK');
    console.log('HOLES',nb,JSON.stringify({samples:events.length,changes,turns}));
    return null;
"""
boot = "await until('','Cards: last scan');"
source = Path("tests/test-apple2js.cjs").read_text()
assert boot in source and "function step(){" in source
source = source.replace("function step(){", observer, 1).replace(boot, boot + run, 1)

with tempfile.TemporaryDirectory() as work:
    w = Path(work)
    (w / "deps").symlink_to(Path(sys.argv[1]).resolve())
    (w / "boot.cjs").write_text(source)
    subprocess.run([sys.executable, "bin-src/brk32/build.py", "-o", w / "holes",
                    "tests/swap-holes.c", "bin-src/brk32/marks.s"], check=True)
    image = Path(os.getenv("TEST_IMAGE", "265bsd-02716.po"))
    volume = Volume(bytearray(image.read_bytes()))
    volume.file(2, "holes", (w / "holes").read_bytes(), 0o100555)
    for count in sys.argv[2:] or ["1", "63"]:
        (w / "private.po").write_bytes(volume.data)
        env = dict(os.environ, BANKS=count, TIMER="2", MB_SLOT="1",
                   IMAGE=str(w / "private.po"), INIT_TEST="1")
        subprocess.run(["node", "boot.cjs", "--console"], cwd=w, env=env,
                       check=True, timeout=900)
