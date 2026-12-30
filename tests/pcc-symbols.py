"""Measure native PCC with a private boot volume, on an emulated 65C02."""
import os,sys,subprocess,tempfile
from pathlib import Path
sys.path.insert(0,'tools')
from installbin import Volume
src=Path('tests/test-apple2js.cjs').read_text()
mark="await until('','Cards: last scan');"
assert mark in src
src=src.replace('300000:80000','9000000:80000').replace(mark,mark+r"""
    for (const n of process.env.SIZES.split(',')) {
        const accepted=Number(n)<=Number(process.env.LIMIT);
        const cmd='cc -o prog'+n+' t'+n+'.c';
        const start=cpu.getCycles();
        await until(cmd,'');
        const result=screen().split('# '+cmd+'\n').at(-1);
        console.log('CYCLES',nb,n,cpu.getCycles()-start,result);
        if(result.includes('OBJECT BYTES')&&!/ERROR|FAIL|ld:|cc:|pcc:/.test(result)){
            assert.ok(accepted);
            await until('prog'+n,'NAMES OK');
            assert.equal(screen().split('# prog'+n+'\n').at(-1).trim().replace(/\n+/g,'\n'),'NAMES OK\n# _');
        }else if(!result.includes('pcc: names full')||accepted)
            throw Error(cmd+'\n'+screen());
    }
    if(process.env.EDGES){
        await until('cc -o scope scope.c','OBJECT BYTES');
        await until('scope','SCOPE OK');
        await until('cc -S dup.c','pcc: duplicate');
        await until('write /.pcc.sym KEEP','SAVED');
        await until('cc -o check check.c',Number(nb)===1?'symbol scratch busy':'OBJECT BYTES');
        await until('cat /.pcc.sym','KEEP');
    }
    await until('fsck','FSCK OK');
    fs.writeFileSync('post.po', Buffer.from((await sp.getBinary(1)).data));
    return null;
""")
disk=Volume(bytearray(Path(os.getenv('TEST_IMAGE','265bsd-02716.po')).read_bytes()))
sizes=os.getenv('SIZES','16,32,64,1024')
for size in map(int,sizes.split(',')):
    # Read symbols on both sides of page boundaries, plus the last slot.
    ids=sorted({0,size//2,size-1,*range(63,size,64)})
    text=''.join('int v%d;\n'%i for i in range(size))+'main(){\n'
    text+=''.join('v%d=%d;\n'%(i,i+1) for i in ids)
    text+=''.join('if(v%d!=%d)return 1;\n'%(i,i+1) for i in ids)
    text+='puts("NAMES OK");return 0;}\n'
    disk.file(2,'t%d.c'%size,text.encode(),0o100644)
if os.getenv("EDGES"):
    # Force lookup and scope exit across the 64-record boundary.
    prefix=''.join('int v%d;\n'%i for i in range(63))
    block='{int a,b;a=3;b=4;v0=v0+a+b;}\n'
    scope=prefix+'main(){v0=0;\n'+block*3+'if(v0==21)puts("SCOPE OK");return 0;}\n'
    check=prefix+'int v63;int v64;'
    for name,code in [('scope',scope),('dup',check+'int v0;'),('check',check)]:
        disk.file(2,name+'.c',(code+'main(){return 0;}'*(name!='scope')).encode(),0o100644)
with tempfile.TemporaryDirectory() as work:
    w=Path(work)
    (w/'deps').symlink_to(Path(sys.argv[1]).resolve())
    (w/'boot.cjs').write_text(src)
    (w/'private.po').write_bytes(disk.data)
    env=dict(os.environ,BANKS=sys.argv[2],TIMER='2',MB_SLOT='1',INIT_TEST='1',
             IMAGE=str(w/'private.po'),SIZES=sizes,LIMIT=os.getenv('LIMIT','1024'))
    subprocess.run(['node','boot.cjs','--console'],cwd=w,env=env,check=True)
    after=Volume(bytearray((w/'post.po').read_bytes()))
    if os.getenv('EDGES'):
        assert after.bytes(after.entries(2)['.pcc.sym']).strip()==b'KEEP'
    else:
        assert '.pcc.sym' not in after.entries(2)
