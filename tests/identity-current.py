"""Check the real BRK programs across two boots of a private disk."""
from pathlib import Path
import tempfile, subprocess, os, sys

script=Path('tests/test-apple2js.cjs').read_text()
marker="await until('','Cards: last scan');"
assert marker in script
probe=r"""
    const checkIdentity=async(cmd,want)=>{
        await until(cmd,'');
        const got=screen().split('# '+cmd+'\n').at(-1).split('\n# _')[0].trim();
        console.log(cmd,'=>',got);
        assert.equal(got,want);
    };
    if(nb===1){
        await checkIdentity('uname','2.65BSD');
        await checkIdentity('uname -s','2.65BSD');
        await checkIdentity('uname -m','65C02');
        await checkIdentity('uname -r','0.27.16');
        await checkIdentity('uname -v','2.65BSD 0.27.16 APPLE2E');
        await checkIdentity('uname -n','265bsd.domain.tld');
        await until('hostname lab.example.org','');
        await checkIdentity('hostname -s','lab');
        await checkIdentity('uname -mn -s','2.65BSD lab.example.org 65C02');
        await until('hostname invalid..name','usage: hostname');
        await until('uname -z','usage: uname');
        fs.writeFileSync('next.po',Buffer.from((await sp.getBinary(1)).data));
    }else{
        await checkIdentity('hostname','lab.example.org');
        await checkIdentity('uname -a','2.65BSD lab.example.org 0.27.16 2.65BSD 0.27.16 APPLE2E 65C02');
        await until('write /etc/hostname lab','SAVED');
        await checkIdentity('uname -n','lab');
    }
    return null;
"""
with tempfile.TemporaryDirectory() as work:
    root=Path(work)
    (root/'deps').symlink_to(Path(sys.argv[1]).resolve())
    (root/'boot.cjs').write_text(script.replace(marker,marker+probe))
    (root/'test.po').write_bytes(Path('265bsd-02716.po').read_bytes())
    for banks,image in [('1','test.po'),('64','next.po')]:
        subprocess.run(['node','boot.cjs','--console'],cwd=root,check=True,
            env=dict(os.environ,BANKS=banks,IMAGE=str(root/image),TIMER='2',MB_SLOT='1',INIT_TEST='1'))
