"""Boot real 65C02 code in a private Apple2js instance."""
from pathlib import Path
import tempfile,sys,os,subprocess,struct
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from installbin import Volume
src=Path('tests/test-apple2js.cjs').read_text()
mark="await until('','Cards: last scan');"
assert mark in src
probe=r"""
    await until('file /wide','MP1 executable');
    await until('/wide','MP1 bank 256 OK');
    await until('file /usr/local/bin/mpcheck','MP1');
    await until('mpcheck reject','MP1 invalid exec preserved');
    await until('mpcheck pipe | cat','MP1 fork execve wait OK');
    await until('mpcheck','MP1 fork execve wait OK');
    await until('b2e 2**8','\n256\n');
    if(process.env.LEGACY_CONSOLE){
    await until('bash-2.05b','bash$ _');
    await until('echo $((2**10+7))','\n1031\n');
    await until('echo $(((2+3)*4))','\n20\n');
    await until('echo $((1?42:9))','\n42\n');
    await until('n=7; echo $((n*6))','\n42\n');
    await until('(( n+=2 )); echo $n','\n9\n');
    await until('(( n==9 )) && echo YES','\nYES\n');
    await until('(( n==10 )) || echo FALSE_OK','\nFALSE_OK\n');
    await until('[[ n -gt 3 ]] && echo GREATER','\nGREATER\n');
    await until('[[ n -le 3 ]] || echo LESS_FALSE','\nLESS_FALSE\n');
    await until('[[ -n $n ]] && echo NONEMPTY','\nNONEMPTY\n');
    await until('[[ -z $missing ]] && echo EMPTY','\nEMPTY\n');
    await until('[[ -d /bin ]] && echo DIR','\nDIR\n');
    await until('for ((i=0;i<3;i++)); do echo $i; done','\n0\n1\n2\n');
    await until('a[9]=nine; a[2]=two','');
    await until('echo ${a[@]}','\ntwo nine\n');
    await until('echo ${!a[@]} ${#a[@]}','\n2 9 2\n');
    await until('a=(red green blue)','');
    await until('echo ${a[@]} ${#a[@]}','\nred green blue 3\n');
    await until('v=abca','');
    await until('echo ${v/a/Z} ${v//a/Z} ${v/#a/Y} ${v/%a/Y}','\nZbca ZbcZ Ybca abcY\n');
    await until('echo $v','\nabca\n');
    await until('exit','# _');
    }
    await until('fsck','FSCK OK');
    return null;
"""
with tempfile.TemporaryDirectory() as work:
    folder=Path(work)
    (folder/'deps').symlink_to(Path(sys.argv[1]).resolve())
    # Create a structurally valid V7 executable with a partial final bank.
    v=Volume(bytearray(Path('265bsd-02716.po').read_bytes()))
    subprocess.run([sys.executable,'bin-src/mp/build.py','--banks','257','-o',
                    folder/'wide','bin-src/mp/wide.c'],check=True)
    data=(folder/'wide').read_bytes()
    v.file(2,'wide',data,0o100555)
    assert v.bytes(v.entries(2)['wide'])==data
    parent=2
    for part in ('usr','local','bin','mpcheck'):
        parent=v.entries(parent)[part]
    broken=bytearray(v.bytes(parent)[:-1])
    struct.pack_into('<H',broken,12,len(broken)-4112)
    v.file(2,'badmp',broken,0o100555)
    (folder/'private.po').write_bytes(v.data)
    (folder/'boot.cjs').write_text(src.replace(mark,mark+probe))
    subprocess.run(['node','boot.cjs','--console'],cwd=folder,check=True,timeout=300,
        env=dict(os.environ,BANKS=sys.argv[2],TIMER='2',MB_SLOT='1',
                 IMAGE=str(folder/'private.po'),INIT_TEST='1'))
