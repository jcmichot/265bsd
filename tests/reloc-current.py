"""Use a private V7 image. No changes to the distributed system."""
from pathlib import Path
import tempfile, sys, os, subprocess, struct
sys.path.insert(0,str(Path('tools').resolve()))
import reloc0407 as linker
from installbin import Volume

sources = ['tests/reloc-current/start.s','tests/reloc-current/main.c']
binary = linker.build(sources,32,256)
info = linker.inspect(binary)
print(info,flush=True)
assert info['bss']==301 and info['data']==8
assert binary == linker.build(sources,32,256)
offset = 16+512+info['text']+info['data']+linker.META.size
assert {kind for _,kind,_ in linker.FIX.iter_unpack(binary[offset:])}=={32,64,128}
for at in [0,6,12,offset-2,offset+2]:
    bad = bytearray(binary)
    bad[at] ^= 0x80
    try:
        linker.inspect(bad)
    except ValueError:
        continue
    raise AssertionError(at)
try:
    linker.build(sources,6400,256)
except ValueError as exc:
    assert 'budget' in str(exc)
else:
    raise AssertionError('oversized process accepted')
# Independently relink at each base. Compare every byte, including
# relocation sites in initialized pointer tables and split immediates.
if sys.argv[2] == '1':
    with tempfile.TemporaryDirectory() as work:
        folder=Path(work)
        cfg=Path('bin-src/reloc/reloc.cfg').read_text().split('FILES {')[0]
        for i,source in enumerate(sources):
            local=folder/Path(source).name
            local.write_bytes(Path(source).read_bytes())
            subprocess.run(['cl65','-t','none','--cpu','65c02','-Os','-c','-o',
                            folder/f'{i}.o',local],cwd=folder,check=True)
        for low in range(256):
            base=0x8200+low
            (folder/'layout').write_text(cfg.replace('$0000',f'${base:04x}').replace('$FFFF','$1900'))
            subprocess.run(['ld65','-C','layout','-o','reference','0.o','1.o','none.lib'],
                           cwd=folder,check=True)
            data=bytearray(binary[528:offset-linker.META.size])
            for at,kind,addend in linker.FIX.iter_unpack(binary[offset:]):
                value=(base+addend)&65535
                if kind==128:
                    struct.pack_into('<H',data,at,value)
                else:
                    data[at]=value>>8 if kind==64 else value&255
            assert data==(folder/'reference').read_bytes(),hex(base)
        print('256 independent ld65 comparisons passed',flush=True)
src = Path('tests/test-apple2js.cjs').read_text()
mark = "await until('','Cards: last scan');"
assert mark in src
src = src.replace('function step(){','''let tracking=false, entryPC=0;
    function step(){
        if(tracking && !entryPC && [0x8200,0x8307].includes(cpu.getPC()))
            entryPC=cpu.getPC();
''')
src = src.replace(mark,mark+'''
    tracking=true;
    await until('/rtest','RELOC OK');
    tracking=false;
    console.log("RELOC",nb,entryPC.toString(16));
    assert.equal(entryPC, nb===1 ? 0x8200 : 0x8307);
    await until('mpcheck','MP1 fork execve wait OK');
    await until('fsck','FSCK OK');
    return null;
''')
with tempfile.TemporaryDirectory() as work:
    folder=Path(work)
    (folder/'deps').symlink_to(Path(sys.argv[1]).resolve())
    v=Volume(bytearray(Path('265bsd-02716.po').read_bytes()))
    v.file(2,'rtest',binary,0o100555)
    (folder/'private.po').write_bytes(v.data)
    (folder/'boot.cjs').write_text(src)
    subprocess.run(['node','boot.cjs','--console'],cwd=folder,check=True,timeout=240,
        env=dict(os.environ,BANKS=sys.argv[2],TIMER='2',MB_SLOT='1',
                 IMAGE=str(folder/'private.po'),INIT_TEST='1'))
