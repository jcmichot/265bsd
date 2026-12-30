"""Drive the actual editor, then compare the persisted V7 bytes on the host."""
import os,sys,subprocess,tempfile
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from installbin import Volume

def content(disk,name):
    node=disk.node(disk.entries(2)[name])
    length=65536*disk.word(node+8)+disk.word(node+10)
    assert length<=65536
    blocks=[]
    for i in range((length+511)//512):
        loc=node+13+3*i if i<10 else disk.word(node+43)*512+4*(i-10)+2
        b=disk.word(loc)
        blocks.append(disk.data[512*b:512*b+512])
    return b''.join(blocks)[:length]

with tempfile.TemporaryDirectory() as work:
    root=Path(work)
    (root/'deps').symlink_to(Path(sys.argv[1]).resolve())
    v=Volume(bytearray(Path('265bsd-02716.po').read_bytes()))
    full=b''.join((str(i).zfill(5)+'a'*58+'\n').encode() for i in range(1024))
    small=full[:11264]
    v.file(2,'small',small,0o100644)
    v.file(2,'large',full[:-1],0o100644)
    node=v.node(v.entries(2)['large'])
    b=list(v.blocks(v.entries(2)['large']))[-1]
    v.data[b*512+511]=10
    v.put(node+8,1);v.put(node+10,0)
    v.file(2,'grow',full[:-1],0o100644)
    (root/'test.po').write_bytes(v.data)
    script=Path('tests/test-apple2js.cjs').read_text()
    marker="await until('','Cards: last scan');"
    assert marker in script
    probe=r"""
    await until('vi note\riRed Red\rRed\x1b:%s/Red/Blue/g\r:wq','VI EXIT');
    await until('cat note','Blue Blue');
    await until('vi small\riStart\x1bG0rZ:wq','VI EXIT');
    await until('size small','11269');
    await until('ln large twin','');
    await until('vi large\riX\x1bG0rZgg0rA:wq','VI EXIT');
    await until('size large','65536');
    await until('vi grow\rGA!\x1b:wq','VI EXIT');
    await until('size grow','65536');
    await until('vi large\rggxu/00512\rrB:w copy\r:q!','VI EXIT');
    await until('size copy','65536');
    await until('mkfile huge 129','66048');
    await until('vi huge','FILE TOO LARGE');
    await until('fsck','FSCK OK');
    fs.writeFileSync('result.po',Buffer.from((await sp.getBinary(1)).data));
    return null;
"""
    (root/'boot.cjs').write_text(script.replace(marker,marker+probe))
    nb=sys.argv[2]
    env=dict(os.environ,BANKS=nb,TIMER='2',MB_SLOT='1',INIT_TEST='1',IMAGE=str(root/'test.po'))
    subprocess.run(['node','boot.cjs','--console'],cwd=root,env=env,check=True,timeout=420)
    disk=Volume((root/'result.po').read_bytes())
    changed=b'A'+full[1:-64]+b'Z'+full[-63:]
    expected={'note':b'Blue Blue\nBlue\n','small':b'Start'+small[:-64]+b'Z'+small[-63:],
              'large':changed,'twin':changed,'grow':full[:-1]+b'!',
              'copy':changed[:32768]+b'B'+changed[32769:]}
    for name,want in expected.items():
        got=content(disk,name)
        assert got==want,(name,len(got),len(want),next((i for i in range(min(len(got),len(want))) if got[i]!=want[i]),None))
        print('PASS',nb,'AUX',name,len(got),'bytes')
