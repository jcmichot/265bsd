"""Preserve V7 identities and block lists. Only rewrite the two utilities."""
from pathlib import Path
import subprocess as sp
from installbin import Volume
from aout import image
out=Path('v3/out')

def install(disk):
    vol=Volume(disk)
    def inode(folder,name):
        return vol.entries(vol.entries(2)[folder])[name]
    def replace(number,data):
        old=vol.bytes(number)
        assert (len(old)+511)//512==(len(data)+511)//512
        for i,b in enumerate(vol.blocks(number)):
            part=data[512*i:512*i+512]
            disk[b*512:b*512+len(part)]=part
        vol.put(vol.node(number)+10,len(data))
        assert vol.bytes(number)==data
    cp=inode('lib','pcopy')
    out.mkdir(exist_ok=True)
    for name in ('tools.c','copy.inc','proput.h'):
        (out/name).write_bytes((Path('x80')/name).read_bytes())
    def compile_cp():
        sp.run(('cl65 -t none --cpu 65c02 -Os -I x80 -I kernel-src/native -D RAW_ARGS '
                '-D CMD_cp -C x80/x.cfg -m v3/out/cp.map -o v3/out/cp '
                'x80/start.s v3/out/tools.c x80/lib.c').split(),check=True)
        return image((out/'cp').read_bytes(),4)
    assert compile_cp()==vol.bytes(cp)
    # These ProDOS buffers and the V7 copy loop are mutually exclusive.
    p=out/'proput.h'
    arrays=['bitmap65','catalog','data65','index65','prior65']
    p.write_text(p.read_text().replace('static u8 bitmap65[512],catalog[512],data65[512],index65[512],prior65[512];',
        '\n'.join(f'#define {k} ((u8*)0x{0xb000+512*i:x})' for i,k in enumerate(arrays))))
    p=out/'copy.inc'
    text=p.read_text().replace('void *buf=(void*)0xbe00;', 'void *buf;')
    text=text.replace('    dest=fs->create', """    fastinit();
    if(FASTBASE<0xb000u)fastalloc(0xb000u-FASTBASE);
    buf=fastalloc(4096);
    if(!buf)return 0;
    dest=fs->create""").replace('    while(pos<size)', '    setupBand(from,size);\n    while(pos<size)')
    text=text.replace('fs->read(from,pos,buf,512)','nextChunk(from,pos,buf,size-pos)')
    text=text.replace('fs->unlink(to,0);return 0;', 'forgetBand(); fs->unlink(to,0);return 0;')
    text=text.replace('        pos+=n;\n    }','        pos+=n;\n    }\n    forgetBand();')
    p.write_text(Path('v3/window.inc').read_text()+text)
    binary=compile_cp()
    end=next(int(r.split()[2],16) for r in (out/'cp.map').read_text().splitlines() if r.startswith('BSS '))
    assert end<0xb000,hex(end)
    from hashlib import sha256
    vol.file(vol.entries(2)['lib'],'pcopy',binary,vol.word(vol.node(cp)),sha256(vol.bytes(cp)).hexdigest())
    from readers import readers
    readers(disk,replace,inode)
    # Change only the immediate of the signed ibs <= 512 bound. The two
    # 2048-byte buffers, short reads, device checks and conversion path stay.
    dd=inode('bin','dd')
    data=bytearray(vol.bytes(dd))
    assert data==Path('tests/llvm12/bin/dd.bin').read_bytes()
    offset=16+0x79f8-0x7000
    assert data[offset-5:offset+2]==bytes.fromhex('c901c8b180e902')
    data[offset+1]=8
    replace(dd,data)
    code=Path('x80/dd.c').read_text().replace('ibs<=512','ibs<=2048')
    (out/'dd.c').write_text(code)
