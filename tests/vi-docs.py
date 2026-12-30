"""Edit both installed ASCII documents and read them after a cold boot."""
import os,sys,subprocess,tempfile
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from installbin import Volume
src=Path('tests/test-apple2js.cjs').read_text()
mark="await until('','Cards: last scan');"
assert mark in src
probe=r"""
    for(const doc of ['README.TXT','TECH.TXT']){
        const path='/usr/local/265BSD/'+doc;
        if(!process.env.COLD)
            await until('vi '+path+'\riTEST-\x1bG0rZ:wq','VI EXIT');
        else await until('vi '+path+'\rGgg:q','VI EXIT');
    }
    await until('fsck','FSCK OK');
    fs.writeFileSync('docs.po',Buffer.from((await sp.getBinary(1)).data));
    return null;
"""
with tempfile.TemporaryDirectory() as work:
    folder=Path(work)
    (folder/'deps').symlink_to(Path(sys.argv[1]).resolve())
    (folder/'boot.cjs').write_text(src.replace(mark,mark+probe))
    image=Path('265bsd-02716.po').resolve()
    for cold in ['', 'yes']:
        subprocess.run(['node','boot.cjs','--console'],cwd=work,check=True,timeout=420,
            env=dict(os.environ,BANKS=sys.argv[2],TIMER='2',MB_SLOT='1',
                     COLD=cold,IMAGE=str(image),INIT_TEST='1'))
        image=folder/'docs.po'
        disk=Volume(bytearray(image.read_bytes()))
        parent=2
        for d in ['usr','local','265BSD']:parent=disk.entries(parent)[d]
        for doc in ['README.TXT','TECH.TXT']:
            original=Path('docs/ascii',doc).read_bytes()
            p=original.rfind(b'\n',0,len(original)-1)+1
            expected=b'TEST-'+original[:p]+b'Z'+original[p+1:]
            actual=disk.bytes(disk.entries(parent)[doc])
            assert actual==expected,(doc,len(actual),len(expected),actual[:10],actual[-36:],expected[-36:])
            print('PASS',sys.argv[2],cold or 'edit',doc,len(actual),flush=True)
