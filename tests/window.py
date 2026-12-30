"""Private 65C02 images, identical executable workload for both X80 ABIs."""
import os,sys,subprocess,tempfile
from pathlib import Path
sys.path.insert(0,'tools')
from installbin import Volume
from aout import image
deps,nb,boot=sys.argv[1:]
src=Path('tests/test-apple2js.cjs').read_text()
mark="await until('','Cards: last scan');"
assert mark in src
src=src.replace('    function step(){','''    let sampling=false, low=0x8000, wide=0x7000, countIRQ=0,entered=false,sawWide=false,wideResult=-1;
    function step(){
        if(sampling){
            const pc=cpu.getPC();
            // Count a software stack pointer only when dereferenced.
            // cc65 updates its two bytes with separate instructions.
            if(pc<0xc000 && cpu.read(pc+1)===0x80 &&
               [0x91,0x92,0xb1,0xb2,0xd1,0xd2,0x71,0xf1].includes(cpu.read(pc))){
                const base=cpu.read(0x81)*256+cpu.read(0x80);
                if(base>=0x7800&&base<=0x8000)low=Math.min(low,base);
                if(base>=0x6d00&&base<=0x7000)wide=Math.min(wide,base);
            }
            if(pc===0x7000)entered=sawWide=true;
            if(pc>=0x6b00 && pc<0x6d00 && cpu.read(pc)===0x60 &&
               cpu.read(pc-1)===0x98)wideResult=cpu.getState().a;
            if(entered && pc>=0x6b00 && pc<0x6d00){
                // First return into the supervisor, before shadow restore.
                let at=0x6e00;
                while(at<0x7000 && cpu.read(at)===0xa5)at++;
                wide=Math.min(wide,at);
                entered=false;
            }
        }
''').replace('if(old!==cpu.getPC()) {','if(old!==cpu.getPC()) { if(sampling&&entered)countIRQ++;')
src=src.replace(mark,mark+r"""
    for(const cmd of process.env.COMMANDS.split(',')){
        low=0x8000;wide=0x7000;countIRQ=0;entered=false;sawWide=false;wideResult=-1;
        const start=cpu.getCycles();
        sampling=true;
        await until(cmd,'');
        sampling=false;
        const out=screen().split('# '+cmd+'\n').at(-1).trim();
        console.log(cmd,cpu.getCycles()-start,0x8000-low,0x7000-wide,countIRQ,out);
        if(cmd.startsWith('win')){
            assert.ok(out.includes('WINDOW OK'));
            if(!cmd.startsWith('win16'))assert.ok(countIRQ>0 && wide>0x6e10);
        }
        assert.ok(low>=0x7e00);
        if(cmd==='over'||cmd==='wrap')assert.ok(!sawWide);
        if(cmd==='damage')assert.ok(sawWide && wideResult===1);
        if(cmd==='winfull d')assert.equal(wideResult,0);
        if(cmd==='large')assert.ok(out.includes('Z'));
        if(cmd==='legacy')assert.ok(out.includes('OBJECT BYTES')||out.includes('missing source'));
        if(cmd==='cat y.tab.h')assert.ok(out.includes('NUMBER'));
        if(cmd==='fsck')assert.ok(out.includes('FSCK OK'));
    }
    return null;
""")
disk=Volume(bytearray(Path(boot).read_bytes()))
with tempfile.TemporaryDirectory() as work:
    w=Path(work)
    (w/'deps').symlink_to(Path(deps).resolve())
    (w/'boot.cjs').write_text(src)
    for src,dst in [('math.y','long.y'),('math.l','long.l')]:
        contents=Path('rootfs/usr/src/lang',src).read_bytes()
        disk.file(2,dst,b' '*4096+contents,0o100644)
    disk.file(2,'z.s',b'.globl _main\n_main: lda #90\njsr $0300\nlda #0\nrts\n.space 20467\n',0o100644)
    if os.getenv('OLD'):
        old=Volume(bytearray(Path(os.environ['OLD']).read_bytes()))
        disk.file(10,'legacy',old.bytes(old.entries(10)['as']),0o101555)
    objects=[]
    for src in ['x80/start.s','x80/lib.c','tests/window.c']:
        local=w/Path(src).name
        local.write_bytes(Path(src).read_bytes())
        obj=local.with_suffix('.o')
        subprocess.run(['cl65','-t','none','--cpu','65c02','-Os','-I','x80',
                        '-D','BSD65_SOURCE_TREE','-c','-o',obj,local],check=True)
        objects.append(obj)
    for name,cfg,origin in [('win16','x',0x8000),('win20','x20',0x7000)]:
        subprocess.run(['ld65','-C',f'x80/{cfg}.cfg','-o',w/'app',*objects,'none.lib'],check=True)
        raw=(w/'app').read_bytes()
        disk.file(10,name,image(raw,4,entry=origin),0o101555)
        if origin==0x7000:
            full=image(raw.ljust(20479,b'\0')+b'Z',4,entry=origin)
            disk.file(10,'winfull',full,0o101555)
            bad=bytearray(full)
            bad[6]=1 # valid file size, but BSS would reach the I/O area
            disk.file(10,'over',bad,0o101555)
            bad[7]=0xaf
            disk.file(10,'wrap',bad,0o101555)
            corrupt=bytes([0x9c,0x00,0x6e,0xa9,0,0x60])
            disk.file(10,'damage',image(corrupt,4,entry=origin),0o101555)
    (w/'private.po').write_bytes(disk.data)
    env=dict(os.environ,BANKS=nb,TIMER='2',MB_SLOT='1',INIT_TEST='1',
             IMAGE=str(w/'private.po'))
    env.setdefault('COMMANDS','win16 a,win20 b,winfull d,over,wrap,damage,win16 e,date,fsck')
    subprocess.run(['node','boot.cjs','--console'],cwd=w,env=env,check=True)
