"""Build the RAM driver and patched clients, leaving the official disk untouched."""
from pathlib import Path
import sys, hashlib, subprocess
sys.path[:0]=['tools','v9']
from installbin import Volume
from aout import image
from web import link

exec(Path('tmp3/gen.py').read_text())
disk=bytearray(Path('265bsd-02740.po').read_bytes())
assert hashlib.sha256(disk).hexdigest()=='8f609c51d1e67789da2e03a4f1a7dd39fd9afb4fd6279acad2d43abed06a5100'
v=Volume(disk)
def update(name,data):
    ino=v.entries(10)[name]
    old=v.bytes(ino)
    if len(data)==len(old):
        for i,b in enumerate(v.blocks(ino)):
            part=data[512*i:512*i+512]
            disk[512*b:512*b+len(part)]=part
    else:
        v.file(10,name,data,v.word(v.node(ino)),hashlib.sha256(old).hexdigest())
    assert v.bytes(v.entries(10)[name])==data

# Preserve WIP2 network clients and allow paths below /tmp.
src=Path('tmp3/fetch.c').read_text()
for name in ['wget','ftp']:
    update(name,link('fetch',src,v.bytes(v.entries(10)[name])))

subprocess.run('cl65 -t none --cpu 65c02 -Os -I x80 -I net3 -I kernel-src/native -C v12/wide.cfg -m tmp3/csget.map -o tmp3/csget x80/start.s tmp3/csget.c x80/lib.c v12/fused.s'.split(),check=True)
assert next(int(l.split()[2],16) for l in Path('tmp3/csget.map').read_text().splitlines() if l.startswith('BSS '))<0xa800
update('csget',image(Path('tmp3/csget').read_bytes(),4,entry=0x7000))
assert disk[0x86003:0x86006]==bytes.fromhex('207484')
disk[0x86003:0x86006]=bytes.fromhex('208708')
cap=Path('tmp3/cap').read_bytes()
assert not any(disk[135:135+len(cap)])
disk[135:135+len(cap)]=cap
# Rebuild the real protocol clients. Null is an existing device. Never
# create, truncate or unlink its node, including on failed requests.
sys.path.insert(0,'v12')
from readers import link as link_net
common=v.bytes(v.entries(10)['nfs'])[16+0x2800:]
for kind in ['nfs','smb']:
    src=Path('v12/out/nfs.c').read_text() if kind=='nfs' else Path('net3/command.c').read_text()
    if kind=='smb':
        backend=Path('v4/out/smb.inc').read_text().replace('CAP 2128','CAP 3664').replace('left > 2048 ? 2048','left > 3584 ? 3584')
        src=src.replace('#include "smb.inc"',backend)
    src=src.replace('fs->find(local)','(strcmp(local,"/dev/null") && fs->find(local))')
    src=src.replace('destination = fs->create(local, 0);','destination = !strcmp(local,"/dev/null") ? 32769u : fs->create(local, 0);')
    src=src.replace('fs->unlink(local, 0);','if(destination!=32769u)fs->unlink(local, 0);')
    raw=link_net('mem'+kind,src,False,0xa800)
    update(kind,image(raw.ljust(0x2800,b'\0')+common,12))
    name='cs'+kind
    code=Path('v12/out/'+name+'.c').read_text()
    code=code.replace('    {if(dest)return','    if(!strcmp(argv[4],"/dev/null"))dest=32769u;\n    else {if(dest)return')
    code=code.replace('if(strcmp(argv[2],"put"))vol','if(dest!=32769u && strcmp(argv[2],"put"))vol')
    Path('tmp3/'+name+'.c').write_text(code)
    subprocess.run(f'cl65 -t none --cpu 65c02 -Os -I x80 -I net3 -I kernel-src/native -C v12/wide.cfg -m tmp3/{name}.map -o tmp3/{name} x80/start.s tmp3/{name}.c x80/lib.c v12/fused.s'.split(),check=True)
    end=next(int(l.split()[2],16) for l in Path('tmp3/'+name+'.map').read_text().splitlines() if l.startswith('BSS '))
    assert end<(0xa7ac if kind=='smb' else 0xaf00)
    update(name,image(Path('tmp3/'+name).read_bytes(),4,entry=0x7000))

for name,limit in [('mount',0xb600),('df',0xb000),('umount',0xb800)]:
    subprocess.run(f'cl65 -t none --cpu 65c02 -Os -D BSD65_SOURCE_TREE -D RAW_ARGS -D CMD_{name} -I tmp3 -I x80 -C x80/x.cfg -m tmp3/{name}.map -o tmp3/{name} x80/start.s tmp3/tools.c x80/lib.c'.split(),check=True)
    end=next(int(l.split()[2],16) for l in Path('tmp3/'+name+'.map').read_text().splitlines() if l.startswith('BSS '))
    print(name,hex(end))
    assert end<limit
    update(name,image(Path('tmp3/'+name).read_bytes(),4))
subprocess.run('cl65 -t none --cpu 65c02 -Os -D BSD65_SOURCE_TREE -I tmp3 -I x80 -C x80/x.cfg -m tmp3/tmpboot.map -o tmp3/tmpboot x80/start.s tmp3/tmpboot.c x80/lib.c'.split(),check=True)
v.file(10,'tmpboot',image(Path('tmp3/tmpboot').read_bytes(),4),0o101500)
rc=v.entries(11)['rc']
data=v.bytes(rc)
v.file(11,'rc',data.replace(b'mount -a\n',b'mount -a\n/bin/tmpboot\n'),v.word(v.node(rc)),hashlib.sha256(data).hexdigest())
# Keep the normal V7 permissions on writable V7 mounts.
for name in ['ls','find','chmod','chgrp','chown']:
    owner=name not in ('ls','find')
    src=Path('x80/'+('owner' if owner else name)+'.c').read_text()
    src=src.replace('if(ino>16384)rep->lflags&=~0222;', '''if(ino>16384 && MKIND[MSERIAL(ino)]!=3)rep->lflags&=~0222;
            if(ino>16384 && (W(0)&DIR))rep->lflags|=W(0)&01000;''')
    src=src.replace('current<32768u)mode&=','current<32768u&&MKIND[MSERIAL(current)]!=3)mode&=')
    if owner:
        src=src.replace('static u16 node[32];','''static u16 node[32];
/* Reuse the kernel's beginWrite / finishWrite pair on a secondary V7 inode.
 * Always restore the root superblock, even when getinode failed. */
static u8 accessRecord(u16 i,u8 put){
    u8 ok;
    if(i<=8192)return os->getinode(i,(u8*)node,put);
    if(i<16384||i>=32768u||MKIND[MSERIAL(i)]!=3)return 0;
    if(!((u8 (*)(u16))0x347a)(i))return 0;
    ok=os->getinode(LOCALINO(i),(u8*)node,put);
    return ((u16 (*)(u16))0x3431)(ok);
}''').replace('ino>8192||!os->getinode(ino,(u8*)node,0)','!accessRecord(ino,0)').replace('os->getinode(ino,(u8*)node,1)','accessRecord(ino,1)')
    path='tmp3/'+name
    Path(path+'.c').write_text(src)
    subprocess.run(f'cl65 -t none --cpu 65c02 -Os -D BSD65_SOURCE_TREE -D CMD_{name} -I x80 -C x80/x.cfg -m {path}.map -o {path} x80/start.s {path}.c x80/lib.c'.split(),check=True)
    update(name,image(Path(path).read_bytes(),4))
subprocess.run('cl65 -t none -o tmp3/remove tmp3/remove.s'.split(),check=True)
start=1026*512+0x374d-0x1000
assert disk[start:start+4]==bytes.fromhex('a086b180')
disk[start:start+129]=Path('tmp3/remove').read_bytes()
subprocess.run('cl65 -t none --cpu 65c02 -Os -D BSD65_SOURCE_TREE -I x80 -C x80/x.cfg -m tmp3/tmptest.map -o tmp3/tmptest x80/start.s tmp3/tmptest.c x80/lib.c'.split(),check=True)
v.file(10,'tmptest',image(Path('tmp3/tmptest').read_bytes(),4),0o101500)
Path('TMPFS-WIP3-02740.po').write_bytes(disk)
