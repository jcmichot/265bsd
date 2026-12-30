"""Boot real 65C02 code in a private Apple2js instance."""
from pathlib import Path
import tempfile,sys,os,subprocess
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from installbin import Volume
src=Path('tests/test-apple2js.cjs').read_text()
src=src.replace("const pc=cpu.getPC();","""const pc=cpu.getPC();
                if (process.env.GNU_TRACE && i===0 && chunk%10000===0) console.log(chunk,pc.toString(16),bank,screen().split("\\n").slice(-2));""")
# Pass the address of _maxproc from the kernel map to check lease transitions.
if os.environ.get('MAXPROC'):
    src=src.replace('const seen=new Set();', """
    const limit=Number(process.env.MAXPROC), history=[];
    const seen=new Set();""").replace('const pc=cpu.getPC();', """
    if (i===0 && active) {
        const slots=main.read(limit>>8,limit&255);
        if ((slots===64 || slots===35) && slots!==history.at(-1))
            history.push(slots);
    }
    const pc=cpu.getPC();""")
mark="await until('','Cards: last scan');"
assert mark in src
probe=r"""
    await until('uname -v','2.65BSD 0.27.39 APPLE2E');
    await until('sysctl kern.osrelease','kern.osrelease: 0.27.39');
    if(nb>1)await until("/gfork","Guest fork OK");
    await until('/bin/bash-2.05b --version', nb===1?'needs 4 MiB':'GNU bash, version 2.05b');
    if(nb>1){
        const mode=process.env.GNU_CASE||"echo";
        if(mode==="interactive"){
            keys.push(...Buffer.from('/bin/bash-2.05b --norc -i\recho $BASH_VERSION\rexit\r'));
            await until('', '2.05b# echo $BASH_VERSION');
            console.log(screen());
            assert.ok(screen().includes('\n2.05b.0'));
        }else if(mode==="jobs"){
            await until("/bin/bash-2.05b -c 'set -m; /bin/sleep 240 & jobs -l; kill $!; wait; echo DONE65'","\nDONE65\n");
            console.log(screen());
            assert.match(screen(),/\n\[1\].*Running.*sleep/);
        }else if(mode==="array"){
            await until("/bin/bash-2.05b -c 'a=(red green blue); echo ${a[1]}'","\ngreen\n");
        }else if(mode==="script"){
            await until('/bin/bash-2.05b /check.sh', '\nSCRIPT65\n');
        }else if(mode==="pipe"){
            await until("/bin/bash-2.05b -c 'echo PIPE65 | /bin/cat'","\nPIPE65\n");
        }else if(mode==="external"){
            await until('/bin/bash-2.05b -c /bin/echo EXEC65','\nEXEC65\n');
        }else await until('/bin/bash-2.05b -c echo GNU65','\nGNU65\n');
    }
    await until('fsck','FSCK OK');
    if(process.env.MAXPROC && nb===64){
        console.log("Slot limits",history);
        assert.deepEqual(history,[64,35,64,35,64,35,64]);
    }
    console.log("GNU AUX PASS",nb);
    return;
"""
with tempfile.TemporaryDirectory() as work:
    folder=Path(work)
    (folder/'deps').symlink_to(Path(sys.argv[1]).resolve())
    v=Volume(bytearray(Path('265bsd-02739.po').read_bytes()))
    entries=v.entries(10)
    assert entries['bash']==entries['bash-1.14.7']!=entries['bash-2.05b']
    assert v.bytes(entries['bash-2.05b'])[19:22]==b'MP1'
    v.file(2,'check.sh',b'x=SCRIPT\necho "${x}65"\n',0o100644)
    v.file(2,'gfork',(Path(sys.argv[3])/'banks/child.mp').read_bytes(),0o100555)

    (folder/'private.po').write_bytes(v.data)
    (folder/'boot.cjs').write_text(src.replace(mark,mark+probe))
    subprocess.run(['node','boot.cjs','--console'],cwd=folder,check=True,timeout=900,
        env=dict(os.environ,BANKS=sys.argv[2],TIMER="2",MB_SLOT="1",
                 IMAGE=str(folder/'private.po'),INIT_TEST='1'))
