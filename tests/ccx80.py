"""Build and run native PCC foreground commands on an isolated volume.

Usage: python3 tests/ccx80.py DEPS AUX_BANKS IMAGE.po
"""
import os
from pathlib import Path
from struct import unpack_from
import subprocess
import sys
import tempfile

sys.path.insert(0, 'tools')
from installbin import Volume

PROGRAM = br'''
leave(){exit(7);}
main(argc,argv)
int argc;
char **argv;
{
    int i, total, c;
    if(argc==4){
        i=0;
        total=0;
        while((c=getchar())!=-1){
            total+=c;
            i++;
        }
        printf("BYTES %d SUM %d\n",i,total);
        return 0;
    }
    total=0;
    for(i=1;i<=5;i++) total+=i*i;
    if(total!=55 || argv[argc]) return 1;
    puts("PCC_X80_OK");
    if(argc==3) printf("%d %s %s\n",argc,argv[1],argv[2]);
    if(argc==2) leave();
    return 0;
}
'''
WIDE = br'''
char gap[16500];
main(argc,argv)
int argc;
char **argv;
{
    gap[16499]=55;
    printf("WIDE %d %s %d\n",argc,argv[1],gap[16499]);
    return 0;
}
'''
COMMANDS = r"""
    const run = async (command, expected) => {
        const start = cpu.getCycles();
        await until(command,'');
        const lines = screen().split('\n');
        const prompt = lines.lastIndexOf('# '+command);
        assert.ok(prompt >= 0, screen());
        const text = lines.slice(prompt+1,-1).join('\n').trim();
        console.log(nb, command, cpu.getCycles()-start, text);
        assert.ok(text.includes(expected));
    };
    await run('cc -x80 -o xp xp.c','OBJECT BYTES');
    await run('file xp','0407');
    await run('xp one two','3 one two');
    await run('echo $?','0');
    await run('xp stop','PCC_X80_OK');
    // X80 reports nonzero as failure, with shell status 1.
    await run('echo $?','1');
    await run('xp | cat','PCC_X80_OK');
    await run('echo abc | xp one two three','BYTES 4 SUM 304');
    await run('cat bytes | xp one two three','BYTES 1540 SUM 8470');
    keys.push(...Buffer.from("xp one two three\rABC\x04"));
    await until('', 'BYTES 3 SUM 198');
    await run('cc -kr -mx80 -o wx wx.c','OBJECT BYTES');
    await run('file wx','X80 20K');
    await run('wx ARG | cat','WIDE 2 ARG 55');
    // A BRK-only routine must fail during link, before an unsafe call.
    await run('cc -x80 -o bad heap.c','_malloc');
    await run('echo RETURN_OK','RETURN_OK');
    fs.writeFileSync(process.env.IMAGE,Buffer.from((await sp.getBinary(1)).data));
    return null;
"""
disk = Volume(bytearray(Path(sys.argv[3]).read_bytes()))
disk.file(2, 'xp.c', PROGRAM, 0o100644)
disk.file(2, 'wx.c', WIDE, 0o100644)
disk.file(2, 'heap.c', b'main(){return malloc(8);}\n', 0o100644)
disk.file(2, 'bytes', bytes(range(1,11))*154, 0o100644)
source = Path('tests/test-apple2js.cjs').read_text()
mark = "await until('','Cards: last scan');"
assert mark in source
source = source.replace('300000:80000','9000000:80000').replace(mark, mark + COMMANDS)
with tempfile.TemporaryDirectory() as work:
    w = Path(work)
    (w/'deps').symlink_to(Path(sys.argv[1]).resolve())
    (w/'boot.cjs').write_text(source)
    (w/'private.po').write_bytes(disk.data)
    env = dict(os.environ, BANKS=sys.argv[2], TIMER='2', MB_SLOT='1',
               INIT_TEST='1', IMAGE=str(w/'private.po'))
    subprocess.run(['node', 'boot.cjs', '--console'], cwd=w, env=env, check=True)
    after = Volume(bytearray((w/'private.po').read_bytes()))
    assert 'bad' not in after.entries(2)
    for name, origin in [('xp', 0x8000), ('wx', 0x7000)]:
        contents = after.bytes(after.entries(2)[name])
        magic, size, _, _, _, entry, _, flags = unpack_from('<8H', contents)
        assert magic == 0o407 and flags == 4 and entry == origin
        assert size + 16 == len(contents)
