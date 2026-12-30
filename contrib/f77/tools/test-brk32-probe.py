#!/usr/bin/env python3
"""Measure the compiler's lex and parser executable ABI (not target ABI).
Use a private 128 KiB Apple2js session and compare both outputs byte for byte.
Run in the project directory with DEPS and IMAGE set. The compiler models
are separate from the output options of /bin/f77.

work=$(mktemp -d)
tools=ports/f77/tools
python3 "$tools/build-brk32-probe.py" . "$work/b" --fast-io
python3 "$tools/build-brk32-probe.py" . "$work/o" --fast-io --overlay
python3 "$tools/test-brk32-probe.py" --bsd . --deps "$DEPS" --image "$IMAGE" --brk32 "$work/b" --overlay "$work/o" --artifacts "$work/abi"

"""
import argparse,os,struct,subprocess,sys,tempfile
from pathlib import Path
if not __debug__:
    raise SystemExit("Disable Python -O to run assertion-based tests")

root=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser()
for n in ('bsd','deps','image','brk32','overlay','artifacts'):
    p.add_argument('--'+n,type=Path,required=True)
a=p.parse_args()
bsd=a.bsd.resolve()
sys.path.insert(0,str(bsd/'tools'))
from installbin import Volume
with tempfile.TemporaryDirectory() as d:
    w=Path(d);disk=Volume(bytearray(a.image.read_bytes()))
    lib=disk.entries(2)['lib']
    # Use the actual installed X80 passes and grammar from the supplied image.
    for label,bins in [('b',a.brk32),('o',a.overlay)]:
        for name in ('lex','parse'):
            data=(bins/('f77'+name)).read_bytes()
            flags=struct.unpack_from('<8H',data)[7]
            assert flags == 1025
            disk.file(lib,label+name,data,0o100555)
    disk.file(2,'args.f',(root/'tests/args.f').read_bytes(),0o100644)
    marker="else await until('','Cards: last scan');"
    script=(bsd/'tests/test-apple2js.cjs').read_text().replace("if(quick==='bench'){","if(true){",1)
    assert script.count(marker) == 1, "Apple2js boot marker changed"
    commands=r"""
    await until('mem','1 AUX BANKS / 128 KIB');
    async function measure(cmd,expected,label) {
        const c=cpu.getCycles(),r=diskReads,w=diskWrites;
        await until(cmd,expected);
        assert.equal(screen().split('\n').at(-2).trim(),expected,cmd);
        console.log('PASSBENCH',label,cpu.getCycles()-c,diskReads-r,diskWrites-w);
    }
    await measure('/lib/f77lex /args.f /xt','F77LEX OK','lex x80');
    await until('/lib/f77decl /xt /nt','F77DECL OK');
    await measure('/lib/f77parse /nt /lib/f77.tbl /xr','F77PARSE OK','parse x80');
    await measure('/lib/blex /args.f /bt','F77LEX OK','lex brk32');
    await measure('/lib/bparse /nt /lib/f77.tbl /br','F77PARSE OK','parse brk32');
    await measure('/lib/olex /args.f /ot','F77LEX OK','lex overlay');
    await measure('/lib/oparse /nt /lib/f77.tbl /or','F77PARSE OK','parse overlay');
    await until('fsck','FSCK OK');
    fs.writeFileSync('result.po',Buffer.from((await sp.getBinary(1)).data));
    return null;
"""
    (w/'boot.cjs').write_text(script.replace(marker,marker+commands))
    (w/'deps').symlink_to(a.deps.resolve());(w/'test.po').write_bytes(disk.data)
    subprocess.run(['node','boot.cjs','--console'],cwd=w,check=True,timeout=1200,
      env=dict(os.environ,BANKS='1',MB_SLOT='1',TIMER='2',INIT_TEST='1',IMAGE=str(w/'test.po')))
    result=Volume(bytearray((w/'result.po').read_bytes()))
    entries=result.entries(2)
    a.artifacts.mkdir(parents=True,exist_ok=True)
    for suffix, length in [('t', 290), ('r', 844)]:
        expected=result.bytes(entries['x'+suffix])
        assert len(expected) == length, (suffix, len(expected), length)
        for prefix in ('x','b','o'):
            actual=result.bytes(entries[prefix+suffix]);assert actual==expected,(prefix,suffix)
            (a.artifacts/(prefix+suffix)).write_bytes(actual)
        print('IDENTICAL',suffix,len(expected),'bytes',flush=True)
