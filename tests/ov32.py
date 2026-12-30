"""Run native PCC overlay tests in Apple2js.

Usage: python3 tests/ov32.py DEPS BANKS IMAGE [--large] [--cc]
--large tests a >64 KiB executable with sparse resident globals.
--cc asks the compiler driver to chain the final link, testing -P cleanup.
"""
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

sys.path.insert(0, 'tools')
from installbin import Volume

def test(deps, banks, image, large, driver):
    # The final slot crosses offset 65535 on the large fixture.
    overlays = 'acdefghb' if large else 'ab'
    count = len(overlays)
    src = Path('tests/test-apple2js.cjs').read_text()
    mark = "await until('','Cards: last scan');"
    assert mark in src
    src = src.replace(mark, mark + r"""
    async function check(cmd, expected) {
        const start = cpu.getCycles();
        await until(cmd, '');
        const result = screen().split('# ' + cmd + '\n').at(-1);
        console.log('CYCLES', nb, cpu.getCycles()-start, cmd, result);
        if (!result.includes(expected) || /ERROR|FAIL|ld:|cc:|pcc:/.test(result))
            throw Error(cmd);
    }
    const overlays = '@FILES@'.split('');
    const driver = process.env.OV_DRIVER === '1';
    for (const file of driver ? overlays : ['main', ...overlays])
        await check('cc -c ' + file + '.c', 'OBJECT BYTES');
    const flags = overlays.map(file => '-V ' + file + '.o').join(' ');
    if (driver)
        await check('cc -kr -mbrk32 -o ov main.c ' + flags, 'OBJECT BYTES');
    else
        await check('ld32 -o ov main.o ' + flags + ' -lc', '');
    await check('ov', 'OVERLAYS OK');
    await check('fsck', 'FSCK OK');
    fs.writeFileSync('ready.po', Buffer.from((await sp.getBinary(1)).data));
    return null;
""").replace('@FILES@', overlays)
    disk = Volume(bytearray(image.read_bytes()))
    # Keep resident global state across switches, verify overlay BSS is
    # reset, and reject both a missing slot and a wrapped 16-bit index.
    main = b'''int count;
common(){
    count=count+1;
    return count;
}
main(){
    if(overlay(0)||alpha()!=12) return 1;
    if(overlay(LAST)||beta()!=56) return 2;
    if(overlay(0)||alpha()!=14) return 3;
    if(!overlay(MISSING)||!overlay(256)) return 4;
    puts80("OVERLAYS OK");
    return 0;
}
'''
    main = main.replace(b'LAST', str(count-1).encode()).replace(b'MISSING', str(count).encode())
    if large:
        main = b'char pad[12288];\n' + main
    disk.file(2, 'main.c', main, 0o100644)
    for name in overlays[1:-1]:
        disk.file(2, name+'.c', ('foo'+name+'(){return 0;}\n').encode(), 0o100644)
    disk.file(2, 'a.c', b'''int counter;
alpha(){
    counter=counter+1;
    return 10+counter+common();
}
''', 0o100644)
    disk.file(2, 'b.c', b'''beta(){
    return common()+54;
}
''', 0o100644)
    with tempfile.TemporaryDirectory() as work:
        w = Path(work)
        (w/'deps').symlink_to(deps.resolve())
        (w/'boot.cjs').write_text(src)
        (w/'test.po').write_bytes(disk.data)
        env = dict(os.environ, BANKS=banks, MB_SLOT='1', TIMER='2',
                   INIT_TEST='1', IMAGE=str(w/'test.po'), OV_DRIVER='1' if driver else '0')
        subprocess.run(['node', 'boot.cjs', '--console'], cwd=w, env=env, check=True)
        ready = Volume(bytearray((w/'ready.po').read_bytes()))
        raw = ready.bytes(ready.entries(2)['ov'])
        h = struct.unpack_from('<8H', raw)
        assert h[7] == 1025 and raw[24:28] == b'BR32'
        assert raw[16+37] == count
        assert len(raw) == 4112 + (h[4]<<16) + h[6] == 4112 + 2048*raw[16+20] + 8192*count
        if large:
            assert h[4] and raw[16+22] > 16   # sparse resident page map
        if driver:
            tmp = ready.entries(2)['tmp']
            assert '.pcc.o' not in ready.entries(tmp)
        start = len(raw) - 8192*count
        assert raw[start:start+8192] != raw[-8192:]
        print('BRK32 overlay image verified', len(raw))

if __name__ == '__main__':
    test(Path(sys.argv[1]), sys.argv[2], Path(sys.argv[3]),
         '--large' in sys.argv[4:], '--cc' in sys.argv[4:])
