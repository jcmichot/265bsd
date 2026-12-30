"""Measure native PCC with a private boot volume, on an emulated 65C02."""
import os,sys,subprocess,tempfile
from pathlib import Path
sys.path.insert(0,'tools')
from installbin import Volume
src=Path('tests/test-apple2js.cjs').read_text()
mark="await until('','Cards: last scan');"
assert mark in src
src=src.replace('300000:80000','9000000:80000').replace(mark,mark+r"""
    const count=process.env.MEMBERS;
    const commands=['cc -o arena a.c','arena','cc -S t.c','as -o t.o t.s',
        'ld -o classic /lib/crt0.o t.o many.a -lc','classic',
        'ld32 -o wide t.o many.a -lc','wide','fsck'];
    if(process.env.LINK_ONLY)commands.splice(0,2);
    if(process.env.EXPECT_LIMIT){
        commands.splice(commands.indexOf('classic'),1);
        commands.splice(commands.indexOf('wide'),1);
    }
    if(process.env.BOUNDARY){
        commands.length=0;
        commands.push('as -o deep.o s0','as -o loop.o cycle',
                      'ranlib many.a','cc -S t.c','as -o t.o t.s',
                      'ld -o classic /lib/crt0.o t.o many.a -lc','classic',
                      'ld32 -o wide t.o many.a -lc','wide','fsck');
    }
    if(process.env.GLOBALS){
        commands.length=0;
        commands.push('ld -s -o g a.o b.o','ld32 -s -o w a.o b.o','fsck');
    }
    for(const cmd of commands){
        const start=cpu.getCycles();
        await until(cmd,'');
        const out=screen().split('# '+cmd+'\n').at(-1).trim();
        console.log(nb,count,cmd,cpu.getCycles()-start,out);
        if(['classic','wide'].includes(cmd))assert.ok(out.includes('CHAIN OK'));
        if(cmd=='arena')assert.ok(out.includes('FAR OK'));
        if(process.env.EXPECT_LIMIT && cmd.includes('many.a'))
            assert.ok(out.includes('link limit'));
        if(cmd.endsWith('cycle'))assert.ok(out.includes('include cycle'));
        if(cmd.endsWith('s0'))assert.ok(out.includes('OBJECT BYTES 512'));
        if(cmd=='fsck')assert.ok(out.includes('FSCK OK'));
    }
    fs.writeFileSync('post.po', Buffer.from((await sp.getBinary(1)).data));
    return null;
""")
disk=Volume(bytearray(Path(sys.argv[3]).read_bytes()))
# Construct an indexed V7 archive. Each member tail-calls its successor
# through a genuine relocation. The last member returns 42 in AX.
from struct import pack
def header(name,size):
    return pack('<14s4xBBHHH',name.encode(),0,0,0o644,0,size)

def chain(count):
    table=bytearray()
    data=bytearray()
    for i in range(count):
        name='_f%d'%i
        table+=pack('<14sH',name.encode(),28+16*count+len(data))
        symbols=pack('<Hc13s',0,b'T',name.encode())
        code=bytes([0xa9,42,0xa2,0,0x60])
        reloc=b''
        if i+1<count:
            symbols+=pack('<Hc13s',0,b'U',('_f%d'%(i+1)).encode())
            code=bytes([0x4c,0,0])
            reloc=pack('<HBBH',1,0,1,0)
        symbols+=pack('<4sH',b'N65!',len(symbols)//16)
        obj=pack('<8H',0o407,len(code),0,0,len(symbols),0,len(reloc),128)+code+reloc+symbols
        data+=header(name+'.o',len(obj))+obj+bytes(len(obj)%2)
    return pack('<H',0o177545)+header('__.SYMDEF',len(table))+table+data

count=int(os.environ.setdefault('MEMBERS','320' if os.getenv('BOUNDARY') else '96'))
disk.file(2,'many.a',chain(count),0o100644)
disk.file(2,'a.c',Path('tests/arena-lib.c').read_bytes(),0o100644)
disk.file(2,'t.c',b'main(){if(f0()==42)puts("CHAIN OK");return 0;}\n',0o100644)
if os.getenv('BOUNDARY'):
    for i in range(24):
        line=f'.include "s{i+1}"' if i<23 else '.ascii "'+'x'*512+'"'
        disk.file(2,'s'+str(i),line.encode(),0o100644)
    disk.file(2,'cycle',b'.include "cycle"\n',0o100644)
if os.getenv('GLOBALS'):
    # Two individually valid symbol trailers, 4,100 names in aggregate.
    for k,name in enumerate(('a.o','b.o')):
        symbols=bytearray()
        for i in range(2050):
            j=k*2050+i
            key=f's{j}'.encode() if j else b'_main'
            symbols+=pack('<Hc13s',0,b'T',key)
        symbols+=pack('<4sH',b'N65!',2050)
        obj=pack('<8H',0o407,1,0,0,len(symbols),0,0,128)+bytes([0x60])+symbols
        disk.file(2,name,obj,0o100644)
with tempfile.TemporaryDirectory() as work:
    w=Path(work)
    (w/'deps').symlink_to(Path(sys.argv[1]).resolve())
    (w/'boot.cjs').write_text(src)
    (w/'private.po').write_bytes(disk.data)
    env=dict(os.environ,BANKS=sys.argv[2],TIMER='2',MB_SLOT='1',INIT_TEST='1',
             IMAGE=str(w/'private.po'))
    subprocess.run(['node','boot.cjs','--console'],cwd=w,env=env,check=True)
    after=Volume(bytearray((w/'post.po').read_bytes()))
    scratch=after.entries(after.entries(2)['tmp'])
    assert '.ld.units' not in scratch and '.ld.sym' not in scratch

    if os.getenv('BOUNDARY'):
        assert 'loop.o' not in after.entries(2)
        assert after.bytes(after.entries(2)['many.a'])==chain(count)
    if os.getenv('GLOBALS'):
        assert {'g','w'} <= set(after.entries(2))
