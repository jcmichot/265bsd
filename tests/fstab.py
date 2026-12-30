"""Test an explicit fstab volume, a shared 2 KiB limit and V7 overflow."""
import os,sys,subprocess,tempfile
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from installbin import Volume
with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp)
    data=bytearray(Path("265bsd-02716.po").read_bytes())
    v=Volume(data)
    v.directory(2,'data')
    f=v.entries(11)['fstab']
    entry=b'# Trial\n/dev/hd1 / v7 rw 1 1\nramfs /ram ramfs rw 0 0\ntmpfs /tmp tmpfs rw,size=2k 0 0\n/dev/hd2 /data prodos ro 0 0\n'
    offset=next(iter(v.blocks(f)))*512
    data[offset:offset+len(entry)]=entry
    v.put(v.node(f)+10,len(entry))
    (path/'test.po').write_bytes(data)
    (path/'deps').symlink_to(Path(sys.argv[1]).resolve())
    tests=r"""
        await until('cat /data/hello','PRODOSOK');
        await until('mount','0/4 pages');
        await until('mkfile /tmp/big 9','4608');
        await until('mount','4/4 pages');
        await until('write /ram/test no','WRITE ERROR');
        await until('rm /tmp/big','REMOVED');
        await until('write /ram/test yes','SAVED');
        await until('mount -a','');
        await until('cat /ram/test','\nyes\n');
        await until('fsck','FSCK OK');
        console.log('FSTAB PASS');return null;
    """
    s=Path('tests/test-apple2js.cjs').read_text().replace('if(process.env.TMP_TEST){','if(true){'+tests)
    (path/'boot.cjs').write_text(s)
    subprocess.run(['node','boot.cjs','--console'],cwd=tmp,check=True,
        env=dict(os.environ,TMP_TEST='custom',TIMER='2',MB_SLOT='1',BANKS='64',IMAGE=str(path/'test.po')))
