"""Private 0.27.40 image. Reopen the emulator disk and compare actual V7 bytes."""
import json,os,sys,subprocess
from pathlib import Path as P
from hashlib import sha256
sys.path.insert(0,'../tools')
from installbin import Volume

folder=P(os.environ.get('BENCHDIR','/tmp/vi2')).resolve()
folder.mkdir(exist_ok=True,parents=True)
if not (folder/'deps').exists():
    (folder/'deps').symlink_to(P(os.environ.get('DEPS','/tmp/deps')).resolve())
# Verify the installed X80 editor variants with the network inode guard.
editor_digests = {
    'vi': 'c8836b0dab2085b83da5657736e2fb18343715062693bae7e980f17f6d622468',
    'ue': 'f001810affd0f248286dd7412ac8ee16dfc0b6b2cdad1f94fa16490ce50a4467',
    'nano': 'e04ead05b777ebebe39cf03cc95ac516acf21014515a3c61739c2bd56278d2fd',
    'vi0': 'a4a45a2a5032451f36af040cfde3ce79ca2d1fbac483715147e55ce2e06c3480',
}

def verify(disk):
    programs = disk.entries(disk.entries(2)['bin'])
    assert programs['ee'] == programs['ue']
    for name, digest in editor_digests.items():
        assert sha256(disk.bytes(programs[name])).hexdigest() == digest
    modules = disk.entries(disk.entries(2)['lib'])
    for name in ('viblock', 'viex', 'vire'):
        assert disk.bytes(modules[name]) == P(name).read_bytes()

cases={}
def add(name,data,keys,want,exe='vi'):
    cases[name]=(data,keys,want,exe)

# Each editor receives its native bindings, with byte-identical input/output.
for exe in ('vi','ee','nano','vi0'):
    data=b'alpha beta gamma\n'*12
    vi=exe.startswith('vi')
    edit='iBSD \x1bjddkp' if vi else 'BSD \x0e\x01\x0b'+('\x19' if exe=='ee' else '\x15')
    add('tiny'+exe,data,edit,b'BSD '+data,exe)
    for size in (4096,65024,262144):
        if size>65536 and exe=='vi0':continue
        data=(b'0123456789abcdef'*4)[:63]+b'\n'
        data=(data*(size//64))[:-1]+b'!'
        edit='xiA\x1bG$xiC\x1bggxiD\x1b' if vi else '\x04A\x1b>\x08C\x1b<\x04D'
        add(str(size)+exe,data,edit,b'D'+data[1:-1]+b'C',exe)
    if exe!='vi0':
        data=b'alpha\nbeta\ngamma\n'
        edit='VjdGP' if vi else '\x1b.\x0e\x0e\x17\x19' if exe=='ee' else '\x0b\x0b\x15'
        add('lines'+exe,data,edit,data,exe)

abc=b'abc\ndef\nghi\n'
add('char',abc,'vly$p',b'abcab\ndef\nghi\n')
add('block',abc,'\x16ljjy$p',b'abcab\ndefde\nghigh\n')
add('reverse',abc,'jjll\x16kkhd',b'a\nd\ng\n')
add('restore',abc,'l\x16ljjdP',abc)
add('short',b'abc\nx\n','\x16ljd',b'abc\nx\n')
add('cancel',abc,'Vj\x1b',abc)
add('linecopy',abc,'VjyGp',abc+b'abc\ndef\n')
add('undo',abc,'ddu',abc)
add('undoins',abc,'iNew\x1bu',abc)
add('undojoin',abc,'Ju',abc)
add('undochar',abc,'rXu',abc)
add('eof',b'abc','yyp',b'abc\nabc\n')
add('read',abc,'/def\rrX',b'abc\nXef\nghi\n')
add('new',None,'inew\rfile\x1b',b'new\nfile')
add('large',b'abc\n'*180,'VGyGp',b'abc\n'*360)
add('bigblock',b'abc\n'*180,'\x16Glly$p',b'abcabc\n'*180)
add('clip64',(b'a'*63+b'\n')*1024,'VGyGp',(b'a'*63+b'\n')*2048)
text=b'tag tag\ntag tag\ntag tag\ntag tag\n'
add('range',text,':2,3 s/tag/sub/g\r',b'tag tag\nsub sub\nsub sub\ntag tag\n')
add('first',text,':2,$s/tag/X/\r',b'tag tag\nX tag\nX tag\nX tag\n')
add('all',text,':%s/tag/tagged/g\r',text.replace(b'tag',b'tagged'))
add('one',text,':3\r:s/tag//g\r',b'tag tag\ntag tag\n \ntag tag\n')
add('invalid',text,':4,2s/tag/Z/g\r:0s/tag/Z/\r:9s/tag/Z/\r',text)
add('same',text,':.,$s#tag#x#g\r',text.replace(b'tag',b'x'))
add('count',abc,'2yyGp',abc+b'abc\ndef\n')
add('del',abc,'2dd',b'ghi\n')
add('multix',abc,'2x',b'c\ndef\nghi\n')
add('goto',abc,'2G2lrX3ggri',b'abc\ndeX\nihi\n')
add('put',abc,'yy2p',b'abc\nabc\n'+abc)
add('mix',abc,'Vjy:2,3s/e/XX/\rGp',b'abc\ndXXf\nghi\nabc\ndef\n')
add('copyto',abc,':w /copyvi\ri!\x1b',b'!'+abc)
add('edges',b'a'*510+b'tagtag\nend',':1,2s/tag/T/g\r',b'a'*510+b'TT\nend')

for test,seq in [('horiz','lh'*24),('vert','jk'*24),('vis','Vjjkk\x1b'*4)]:
    data=(b'abc def ghi jkl mno pqr stu vwx yz\n'*22)
    add(test,data,seq,data)
add('digits',b'abc12 xy7\nx 5678\nend44\n',':1,2 s/[0-9][0-9]*/N/g\r',b'abcN xyN\nx N\nend44\n')
add('anchor',abc,':%s/^/BEGIN /\r:2,$s/$/!/\r',b'BEGIN abc\nBEGIN def!\nBEGIN ghi!\n')
add('wild',b'tag123tag out\ntag456tag x\n',':%s/tag.*tag/Q/\r',b'Q out\nQ x\n')
add('rescan',abc,'/d.f\rrZ',b'abc\nZef\nghi\n')
add('reject',abc,':%s/[bad/z/g\r',abc)
add('multi',b'123456789012345\n','12lrX',b'123456789012X45\n')
add('screen',abc,'ljkhl',abc)
add('overflow',b'tag\n'+(b'a'*63+b'\n')*4095+b'b'*60,':1s/tag/long/\r',b'tag\n'+(b'a'*63+b'\n')*4095+b'b'*60)
add('cross',b'x\n'*32768+b'tag tag\n',':32769s/tag/Q/g\r',b'x\n'*32768+b'Q Q\n')
add('oldregex',abc,'/d.f\rrZ',b'abc\nZef\nghi\n','vi0')
add('uemain',abc,'\x1b.\x0e\x1bw\x1b>\x19',abc+b'abc\n','ue')
add('naread',abc,'\x12/char\r',abc+abc,'nano')
add('nawrap',b'a'*68+b' xyz','\x05t',b'a'*68+b'\nxyzt','nano')
if 'exitwq' in os.environ.get('CASES',''):
    for case in ('exitwq','exitx','exitZZ','discard'):
        add(case,abc,'i!\x1b',abc if case=='discard' else b'!'+abc)
    add('triple',abc,'3yyGp',abc+abc)
    add('firstlast',text,':1,4 s/tag/sub/g\r',text.replace(b'tag',b'sub'))
    add('outside',abc,':2,8s/b/Z/g\r',abc)
    add('canceled',abc,':%s/a/X/g\x1b',abc)

def fixtures():
    disk=Volume(bytearray(P('../265bsd-02740.po').read_bytes()))
    verify(disk)
    if os.environ.get('BASELINE'):
        disk.file(disk.entries(2)['bin'],'vi',P('../viw/vi').read_bytes(),0o101555,known=editor_digests['vi'])
    for name,(data,_,_,_) in cases.items():
        if data is not None:
            disk.file(2,name,data,0o100644)
    (folder/'test.po').write_bytes(disk.data)

if '--image' in sys.argv:
    fixtures()
    sys.exit()
src=P('../tests/test-apple2js.cjs').read_text()
# This console test never uses the unmodified snapshot. Avoid two extra
# disk copies on constrained hosts. The emulated sectors remain identical.
src=src.replace("const initial=Buffer.from(bytes);","const initial=bytes;")
src=src.replace("Uint8Array.from(fs.readFileSync(process.env.IMAGE||'out/bsd65.po'))",
                "fs.readFileSync(process.env.IMAGE); fs.unlinkSync('test.po')")
# Each SmartPort sector is a disjoint window on the private input buffer.
# The disk model replaces a window on writes. This avoids 65535 copies.
src=src.replace("const source = fs.readFileSync(path, 'utf8');",
    """const source = fs.readFileSync(path, 'utf8').replace(
        'new Uint8Array(rawData.slice(offset, offset + 0x200))',
        'new Uint8Array(rawData, offset, 512)');""")
mark="else await until('','Cards: last scan');"
assert mark in src
probe=r"""
    for(const [name,exe,edit] of JSON.parse(process.env.CASES)){
        const command=exe+' /'+name+'\r';
        let [save,quit,exit]=['ee','ue'].includes(exe)?['\x18s','\x18q','UE EXIT']:
            exe==='nano'?['\x0f\r','\x18','NANO EXIT']:[':w\r',':q\r','VI EXIT'];
        const combined={exitwq:':wq\r',exitx:':x\r',exitZZ:'ZZ',discard:':q!\r'};
        if(combined[name]){save='';quit=combined[name];}
        const start=cpu.getCycles();
        stamps=[]; currentCase=name;
        keys.push(...Buffer.from(command+edit+save+quit));
        await until('',exit);
        const i=command.length, j=i+edit.length;
        assert.equal(stamps.length,j+save.length+quit.length);
        console.log('RESULT',nb,name,exe,stamps[i]-start,stamps[j]-stamps[i],
            stamps[j+save.length]-stamps[j],cpu.getCycles()-start);
    }
    // Reuse the input buffer when exporting SmartPort sectors.
    for(let i=0;i<blocks;i++)bytes.set(await sp.disks[1].read(i),512*i);
    fs.writeFileSync('test.po',bytes);
    return;
"""
src=src.replace(mark,mark+probe).replace('const seen=new Set();','let stamps=[],currentCase; const seen=new Set();')
# Check the inverse selection in MAIN and AUX immediately before y.
hook="""if(keys.length){
    stamps.push(cpu.getCycles());
    if(currentCase==='screen' && keys[0]===58){
        const glyph=(x,y)=>(x%2?main:banks[0]).read(4+Math.floor(y/2),128*(y%2)+Math.floor(x/2));
        for(let y=0;y<3;y++)for(let x=0;x<3;x++)
            assert.equal(glyph(x,y)<128,y===0&&x===1);
        console.log('CURSOR OK',nb);
    }
    if(currentCase==='block' && keys[0]===121){
        const cell=(y,x)=>(x%2?main:banks[0]).read(4+Math.floor(y/2),128*(y%2)+Math.floor(x/2));
        for(let y=0;y<3;y++){
            assert.ok(cell(y,0)<128 && cell(y,1)<128 && cell(y,2)>=128);
        }
        console.log('RECTANGLE OK',nb);
    }
} keys.shift(); reads=0;"""
src=src.replace('keys.shift(); reads=0;',hook)
(folder/'boot.cjs').write_text(src)
selected=os.environ.get('CASES',' '.join(cases)).split()
for nb in sys.argv[1:] or ['1','31']:
    fixtures()
    seq=[[n,cases[n][3],cases[n][1]] for n in selected]
    subprocess.run(['node','boot.cjs','--console'],cwd=folder,check=True,env=dict(os.environ,
        BANKS=nb,TIMER='2',MB_SLOT='1',IMAGE='test.po',INIT_TEST='1',CASES=json.dumps(seq)))
    result=Volume((folder/'test.po').read_bytes())
    if os.environ.get('BASELINE'):
        assert result.bytes(result.entries(result.entries(2)['bin'])['vi'])==P('../viw/vi').read_bytes()
    else:
        verify(result)
    files=result.entries(2)
    if 'copyto' in selected:assert result.bytes(files['copyvi'])==abc
    assert not {'.vi-page','.vi-save','.ue-page','.ue-save','.na-page','.na-save'} & files.keys()
    for name in selected:
        got=result.bytes(files[name])
        want=cases[name][2]
        assert got==want,(name,len(got),got[:60],want[:60])
        print('VERIFIED',nb,name,len(got),sha256(got).hexdigest(),flush=True)
    del result
