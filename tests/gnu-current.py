"""Boot real 65C02 code in a private Apple2js instance."""
from pathlib import Path
import tempfile,sys,os,subprocess,struct
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from installbin import Volume
src=Path('tests/test-apple2js.cjs').read_text()
mark="await until('','Cards: last scan');"
assert mark in src
probe=r"""
    await until('/datacheck','Data OK');
    await until('/ttycheck','TTY OK');
    await until('/sigcheck','Signals OK');
    await until('/rtcheck','Runtime OK');
    await until('/pagecheck','Pager OK');
    fs.writeFileSync('paged.po',Buffer.from((await sp.getBinary(1)).data));
    await until('/entrycheck one two','MP1 startup OK');
    await until('/filecheck','GNU V7 OK');
    await until('/abicheck','GNU ABI OK');
    await until('/gnucheck','GNU Readline bank calls OK');
    await until('fsck','FSCK OK');
    console.log("GNU BANK PASS",nb);
    return;

"""
with tempfile.TemporaryDirectory() as work:
    folder=Path(work)
    (folder/'deps').symlink_to(Path(sys.argv[1]).resolve())
    v=Volume(bytearray(Path('265bsd-02739.po').read_bytes()))
    data=(Path(sys.argv[3])/'banks/test.mp').read_bytes()
    v.file(2,'gnucheck',data,0o100555)
    v.file(2,'datacheck',(Path(sys.argv[3])/'banks/data.mp').read_bytes(),0o100555)
    v.file(2,'ttycheck',(Path(sys.argv[3])/'banks/tty.mp').read_bytes(),0o100555)
    v.file(2,'sigcheck',(Path(sys.argv[3])/'banks/sig.mp').read_bytes(),0o100555)
    v.file(2,'rtcheck',(Path(sys.argv[3])/'banks/rt.mp').read_bytes(),0o100555)
    v.file(2,'pagecheck',(Path(sys.argv[3])/'banks/pages.mp').read_bytes(),0o100555)
    v.file(2,'entrycheck',(Path(sys.argv[3])/'banks/entry.mp').read_bytes(),0o100555)
    v.file(2,'filecheck',(Path(sys.argv[3])/'banks/files.mp').read_bytes(),0o100555)
    v.file(2,'abicheck',(Path(sys.argv[3])/'banks/abi.mp').read_bytes(),0o100555)
    assert v.bytes(v.entries(2)['gnucheck'])==data
    (folder/'private.po').write_bytes(v.data)
    (folder/'boot.cjs').write_text(src.replace(mark,mark+probe))
    subprocess.run(['node','boot.cjs','--console'],cwd=folder,check=True,timeout=300,
        env=dict(os.environ,BANKS=sys.argv[2],TIMER='2',MB_SLOT='1',
                 IMAGE=str(folder/'private.po'),INIT_TEST='1'))
    paged=Volume((folder/'paged.po').read_bytes())
    assert paged.word(paged.node(paged.entries(2)['private']))&0o777==0o600
    dumped=paged.bytes(paged.entries(2)['words'])
    assert dumped==(Path(sys.argv[3])/'parser.bin').read_bytes()
    print(len(dumped)//2,'parser words verified')
