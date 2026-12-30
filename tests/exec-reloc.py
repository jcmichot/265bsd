"""Measure identical commands on two private disks. Never write the source images."""
from pathlib import Path
import tempfile, sys, os, subprocess, struct
sys.path.insert(0,str(Path('tools').resolve()))
import reloc0407 as linker
from installbin import Volume
from aout import image
here=Path('tests/reloc-current').resolve()
sources=[here/'start.s',here/'main.c']
profiles=[int(s) for s in sys.argv[2:]]
src=Path('tests/test-apple2js.cjs').read_text()
mark="await until('','Cards: last scan');"
assert mark in src
src=src.replace('function step(){','''
    const readPC=Number(process.env.READ_PC||0);
    let watch=false, batches=[], overlayCycles=0;
    function step(){
        if(watch && cpu.getPC()===readPC){
            const r=cpu.getState();
            const size=r.a+256*r.x;
            if(size===80 || size===65)batches.push(size);
        }
''').replace('                cpu.step();','''                const ip=cpu.getPC(), before=cpu.getCycles();
                cpu.step();
                if(watch && ip>=0xae00 && ip<0xb800)overlayCycles+=cpu.getCycles()-before;
''',1)
src=src.replace(mark,mark+'''
    async function measure(cmd,expected){
        watch=true;batches=[];overlayCycles=0;
        let now=cpu.getCycles();
        await until(cmd,expected);
        watch=false;
        console.log('PROFILE',cmd,overlayCycles,batches.join(','));
        if(cmd==='/invoke /dual' && readPC)
            assert.deepEqual(batches,process.env.MODE==='prev'?[80,65,80,65]:[80,65]);
        console.log('TIMING',process.env.MODE,nb,cmd,cpu.getCycles()-now);
    }
    await measure('/dual','X80 OK');
    await measure('/small','RELOC OK');
    await measure('/invoke /dual','RELOC OK');
    await measure('/large','BRK32 OK');
    await measure('/invoke /large','BRK32 OK');
    if(process.env.MODE==='auto'){
        await until('/invoke /identity','IDENTITY OK');
        await until('/invoke /identity32','IDENTITY OK');
        await until('/invoke /broken','EXEC REJECTED');
        await until('/invoke /badbig','EXEC REJECTED');
        await until('/invoke /padded','RELOC OK');
        await until('/invoke /missing','EXEC REJECTED');
    }
    await until('mpcheck','MP1 fork execve wait OK');
    await until('fsck','FSCK OK');
    return null;
''')
with tempfile.TemporaryDirectory() as work:
    w=Path(work)
    (w/'deps').symlink_to(Path(sys.argv[1]).resolve())
    (w/'boot.cjs').write_text(src)
    def run(*cmd):
        subprocess.run(cmd,check=True)
    run('ca65',here/'foreground.s','-o',w/'x.o')
    run('ld65','-t','none',w/'x.o','-o',w/'x')
    x=image((w/'x').read_bytes(),4)
    for name in ('exec','large'):
        (w/(name+'.c')).write_bytes((here/(name+'.c')).read_bytes())
    run(sys.executable,'bin-src/mp/build.py','--banks','1','-o',w/'invoke',w/'exec.c',here/'pid.s')
    run(sys.executable,'bin-src/brk32/build.py','-o',w/'large',w/'large.c')
    large=(w/'large').read_bytes()
    # Fixed 0.27.2 reference: link the same scheduled code at $8000.
    layout=(linker.SRC/'reloc.cfg').read_text().split('FILES {')[0]
    (w/'fixed.cfg').write_text(layout.replace('$0000','$8000').replace('$FFFF','$1b00'))
    for i,source in enumerate(sources):
        local=w/source.name
        local.write_bytes(source.read_bytes())
        run('cl65','-t','none','--cpu','65c02','-Os','-c','-o',w/f'{i}.o',local)
    run('ld65','-C',w/'fixed.cfg','-o',w/'fixed',w/'0.o',w/'1.o','none.lib')
    raw=(w/'fixed').read_bytes()
    old=struct.pack('<8H',0o407,len(raw),0,512,0,0x8000,0,1)+raw
    small=linker.auto_image(sources,32,256)
    dual=linker.auto_image(sources,32,256,x)
    big=linker.auto_image([here/'large.s',here/'large.c'],32,256,None,large)
    verify=[here/'verify.s',here/'pid.s']
    run(sys.executable,'bin-src/brk32/build.py','-o',w/'id32',here/'pid.s',here/'verify-aux.s')
    identity=linker.auto_image(verify,32,256)
    identity32=linker.auto_image(verify,8192,256,None,(w/'id32').read_bytes())
    broken=bytearray(small)
    broken[-3]=0xff
    (w/'pad.s').write_text('.rodata\n.res 1800, $ea\n')
    padded=linker.auto_image([*sources,w/'pad.s'],32,256)
    badbig=bytearray(padded)
    badbig[-3]=0xff
    if os.getenv('LINK_COMPARE'):
        fixed = linker.cheapest(sources,32,256)
        assert fixed[16:] == raw
        assert linker.cheapest(sources,32,256,x,mode='foreground') == x
        assert linker.cheapest(sources,32,256,x) == dual
        assert linker.cheapest([here/'large.s',here/'large.c'],32,256,None,large) == large
        # The base image gets the previous runtime descriptors.
        old, x, large_old = small, dual, big
        small, big = fixed, large
        identity = linker.cheapest(verify,32,256)
        identity32 = linker.cheapest(verify,8192,256,None,(w/'id32').read_bytes())
    else:
        large_old = large
    disks={'base':os.getenv('BASE_IMAGE'),'prev':os.getenv('PREVIOUS_IMAGE'),
           'auto':os.getenv('TEST_IMAGE','265bsd-02716.po')}
    modes=os.getenv('MODES','auto').split()
    for mode in modes:
        disk=disks[mode]
        v=Volume(bytearray(Path(disk).read_bytes()))
        for name,data in [('invoke',(w/'invoke').read_bytes()),('small',small if mode!='base' else old),
                          ('dual',dual if mode!='base' else x),('large',big if mode!='base' else large_old),
                          ('broken',broken),('padded',padded),('badbig',badbig),('identity',identity),('identity32',identity32)]:
            v.file(2,name,data,0o101555 if name=='dual' else 0o100555)
        (w/(mode+'.po')).write_bytes(v.data)
    # The reference shell has no dual-ABI dispatch. Point execve at the
    # identical scheduled payload in a separate file.
    (w/'boot.cjs').write_text(src.replace("measure('/invoke /dual'", "measure(process.env.MODE==='base'||process.env.LINK_COMPARE?'/invoke /small':'/invoke /dual'"))
    for n in profiles:
        for mode in modes:
            symbols=os.getenv(mode.upper()+'_LABELS')
            readpc=next(int(r.split()[1],16) for r in Path(symbols).read_text().splitlines()
                        if r.endswith('._nodeRead')) if symbols else 0
            subprocess.run(['node','boot.cjs','--console'],cwd=w,check=True,timeout=240,
                env=dict(os.environ,BANKS=str(n),TIMER='2',MB_SLOT='1',MODE=mode,READ_PC=str(readpc),
                         IMAGE=str(w/(mode+'.po')),INIT_TEST='1'))
