"""Measure identical C workloads in Apple2js on a private copy of the V7 disk."""
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1]/'tools'))
from installbin import Volume

src = Path('tests/test-apple2js.cjs').read_text()
mark = "await until('','Cards: last scan');"
assert mark in src
probe = r"""
    await until('file /usr/local/bin/br32','BRK32 executable');
    // Observe the actual writes, including the release/reacquire pair
    // inside execve where polling at the next user marker would miss it.
    let transitions=[];
    if(process.env.LEASES){
        const base=Number(process.env.LEASES), write=main.write.bind(main);
        main.write=(p,o,v)=>{
            write(p,o,v);
            const addr=p*256+o;
            if(addr>base && addr<=base+4 && transitions.at(-1)!==live())
                transitions.push(live());
        };
    }
    for (const cmd of ['/br8','br32','br32ov']) {
        const small = nb === 2 && cmd !== '/br8';
        // Each phase has a distinct completion marker, not a match on
        // text left behind by a previous invocation.
        transitions=[0]; hist={};
        stamps = {};
        irqs = 0;
        switches=[];
        switchSamples=[];
        counts=profile();
        pending=null;
        const maxAddr=Number(process.env.MAXPROC||0);
        const slots=()=>main.read(maxAddr>>8,maxAddr&255);
        const limit=slots();
        const start = cpu.getCycles();
        await until(cmd,small?'BRK32: requires':'FORK EXEC OK');
        if(process.env.LEASES)assert.equal(live(),0,"bank leaked at exit");
        if(maxAddr)assert.equal(slots(),limit,"guest reservation leaked");
        if(small) {
            assert.equal(stamps[1],undefined);
            console.log('REFUSED',cmd,nb);
            continue;
        }
        if(process.env.LEASES && cmd!=='/br8'){
            console.log("LEASES",cmd,transitions.join(','));
            assert.deepEqual(transitions,cmd==='br32'?[0,1,2,1,0]:[0,1,2,1,2,1,0]);
        }
        const t = n => stamps[n].at;
        assert.ok(stamps[13] && irqs>0,'missing completion or IRQ');
        assert.ok(Math.max(t(9),t(10)) < Math.min(t(11),t(12)),
                  'both CPU-only loops must start before either ends');
        if(cmd!=='/br8') {
            if(nb>1)assert.notEqual(stamps[9].bank,stamps[10].bank);
            assert.equal(stamps[1].bank,stamps[13].bank);
        }
        console.log("PROFILE",cmd,hist);
        switches.sort((a,b)=>a-b);
        if(pidAddr)assert.ok(switches.length>0,"no IRQ task switch");
        // The middle IRQ sample is selected by duration, not by I/O
        // count. Also report totals for workloads with unequal samples.
        switchSamples.sort((a,b)=>a.cycles-b.cycles);
        const middle=switchSamples[switchSamples.length>>1];
        if(middle)assert.equal(middle.cycles,switches[switches.length>>1]);
        const switchTotal=profile();
        for(const sample of switchSamples){
            for(const name in sample)switchTotal[name]+=sample[name];
        }
        const first=t(9)<t(10)?9:10;
        console.log('DETAIL',nb,cmd,JSON.stringify({
            forkFirst:difference(stamps[first].profile,stamps[8].profile),
            forkThroughWait:difference(stamps[13].profile,stamps[8].profile),
            switchMedian:middle, switchTotal, switches:switchSamples.length
        }));
        console.log('METRICS',nb,cmd,JSON.stringify({
            switches:switches.length, switchMedian:switches[switches.length>>1],
            overlayPair:stamps[15]?t(15)-t(14):0,
            launch:t(1)-start, alloc16:t(3)-t(2), loop:t(5)-t(4),
            yields20:t(7)-t(6), forkFirst:Math.min(t(9),t(10))-t(8),
            forkThroughWait:t(13)-t(8), guestIRQs:irqs,
            total:cpu.getCycles()-start
        }));
    }
    stamps=null;
    await until('mpcheck','MP1 fork execve wait OK');
    await until('fsck','FSCK OK');
    return null;
"""
src = src.replace('function step(){',r"""
    // With symbols from this exact build, time IRQ acceptance to the
    // final RTI in the other task. Discard same-task ticks and syscalls.
    const pidAddr=Number(process.env.PID_ADDR||0);
    function live(){
        const a=Number(process.env.LEASES);
        return [1,2,3,4].reduce((n,i)=>n+main.read((a+i)>>8,(a+i)&255),0);
    }
    // Profile from the fork marker through wait. Take snapshots at IRQ
    // entry and task return to exclude same-process interrupts. Counts
    // come from the firmware entry on MAIN, including direct swap calls.
    function profile(){
        return {cycles:0,reads:0,writes:0,copyCalls:0,copyCycles:0,
                romCycles:0,superCycles:0,procCycles:0};
    }
    function snapshot(){
        return {...counts,cycles:cpu.getCycles()};
    }
    function difference(end,start){
        const result={};
        for(const name in end)result[name]=end[name]-start[name];
        return result;
    }
    let counts=profile(),switchSamples=[];
    let hist={};
    let stamps=null,irqs=0,switches=[],pending=null;
    const userPC = pc => stamps[1].aux ? pc>=0x800 && pc<0x8800 :
                                          pc>=0x8000 && pc<0x8800;
    function step(){
        if(stamps){
            const pc=cpu.getPC();
            if((pc>=0x800 && pc<0x1800 || pc>=0x8000 && pc<0x9000) &&
               cpu.read(pc)===0x2c && cpu.read(pc+1)===7 && cpu.read(pc+2)===159){
                const id=cpu.getState().a;
                stamps[id]={at:cpu.getCycles(),bank,aux:mmu.auxread,profile:snapshot()};
                if(mmu.auxread && process.env.LEASES && [1,9,10,13].includes(id)){
                    assert.equal(live(),id===1||id===13?1:2,"unexpected bank count");
                }
                console.log('MARK',id,cpu.getCycles(),bank);
            }
        }
""").replace("                cpu.step();",r"""
                const phase=stamps && stamps[8] && !stamps[9] && !stamps[10] ? "fork" : pending ? "switch" : "";
                const pre=cpu.getCycles(), ip=cpu.getPC();
                const returning=pending && cpu.read(cpu.getPC())===0x40;
                const measuring=stamps && stamps[8] && !stamps[13];
                if(measuring && ip===0x880 && !mmu.auxread){
                    const op=cpu.read(0x42);
                    if(op===1)counts.reads++;
                    if(op===2)counts.writes++;
                }
                cpu.step();
                if(measuring){
                    const cost=cpu.getCycles()-pre;
                    if(ip>=0xd040 && ip<0xd080){
                        if(ip===0xd040)counts.copyCalls++;
                        counts.copyCycles+=cost;
                    }else if((ip>>8)===0xc0+drive)counts.romCycles+=cost;
                    else if(ip>=0x8000 && ip<0x9000)counts.superCycles+=cost;
                    else if(ip>=0xa000 && ip<0xc000)counts.procCycles+=cost;
                }
                if(phase){
                    const tag=phase+(ip>=0xd040&&ip<0xd080?":aux":ip>=0x8000&&ip<0x9000?":super":ip>=0xa000&&ip<0xc000?":proc":":other");
                    hist[tag]=(hist[tag]||0)+cpu.getCycles()-pre;
                }
                if(returning && userPC(cpu.getPC()) &&
                    (!stamps[1].aux || mmu.auxread)){
                    if(stamps[1].bank ? bank!==pending.bank : cpu.read(pidAddr)!==pending.pid){
                        switches.push(cpu.getCycles()-pending.time);
                        switchSamples.push(difference(snapshot(),pending.profile));
                    }
                    pending=null;
                }
""",1).replace('resume=old;entry=now;',r"""
                        if(pidAddr && stamps && stamps[9] && stamps[10] &&
                           !stamps[11] && !stamps[12] && userPC(old) &&
                           (!stamps[1].aux || mmu.auxread))
                            pending={bank,pid:cpu.read(pidAddr),time:now,
                                     profile:{...counts,cycles:now}};
                        if(stamps && stamps[4] && !stamps[5] &&
                           (old>=0x800 && old<0x1800 || old>=0x8000 && old<0x8800))
                            irqs++;
                        resume=old;entry=now;""")

with tempfile.TemporaryDirectory() as work:
    folder=Path(work)
    (folder/'deps').symlink_to(Path(sys.argv[1]).resolve())
    v=Volume(bytearray(Path(os.getenv('TEST_IMAGE','265bsd-02716.po')).read_bytes()))
    # Reserve the classic BSS explicitly below the kernel's initial break.
    root=Path.cwd()
    for file in ('mp/start.s','brk32/probe.c','brk32/marks.s','brk32/classic.s'):
        (folder/Path(file).name).write_bytes((root/'bin-src'/file).read_bytes())
    subprocess.run(['cl65','-t','none','--cpu','65c02','-Os','-I',root/'bin-src',
                    '-I',root/'bin-src/mp','-C',root/'bin-src/user.cfg','-o','classic',
                    'start.s','probe.c',
                    'marks.s','classic.s'],
                   cwd=folder,check=True)
    raw=(folder/'classic').read_bytes().ljust(2048,b'\0')
    v.file(2,'br8',struct.pack('<8H',0o407,len(raw),0,512,0,0x8000,0,1)+raw,0o100555)
    if os.getenv('DENSE_BRK32') == '1':
        # Rebuild the same two probes with an initialized 24 KiB heap.
        # The release images stay read-only. Only the private disk changes.
        from hashlib import sha256
        sources = Path(os.getenv('TEST_SOURCE', '.')).resolve()/'bin-src'
        br32 = sources/'brk32'
        text = (br32/'probe.c').read_text()
        anchor = '    p[24575]=37;'
        assert text.count(anchor) == 1
        (folder/'dense.c').write_text(text.replace(anchor,
                '    memset(p,0x55,24576);\n' + anchor))
        target = 2
        for component in ('usr', 'local', 'bin'):
            target = v.entries(target)[component]
        for name, overlays in [('br32', '0'), ('br32ov', '2')]:
            executable = folder/name
            subprocess.run([sys.executable, br32/'build.py', '--overlays', overlays,
                            '-o', executable, folder/'dense.c', br32/'marks.s'], check=True)
            existing = v.bytes(v.entries(target)[name])
            v.file(target, name, executable.read_bytes(), 0o100555,
                   known=sha256(existing).hexdigest())
    (folder/'private.po').write_bytes(v.data)
    (folder/'boot.cjs').write_text(src.replace(mark,mark+probe))
    subprocess.run(['node','boot.cjs','--console'],cwd=folder,check=True,timeout=900,
        env=dict(os.environ,BANKS=sys.argv[2],TIMER='2',MB_SLOT='1',
                 IMAGE=str(folder/'private.po'),INIT_TEST='1'))
