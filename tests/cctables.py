"""Assemble all supported opcodes on the guest and verify their raw bytes.
Check the K&R preprocessor's shared line buffer with nested include files.
Usage: python3 tests/cctables.py DEPS AUX_BANKS IMAGE
"""
from pathlib import Path
import os
import subprocess
import sys
import tempfile

sys.path.insert(0,"tools")
from installbin import Volume


def opcodes():
    # Use the authoritative W65C02 table, independent of the generated
    # hash chains, short mnemonics and addressing-mode rows.
    text = Path("x80/opcodes.py").read_text()
    table = text.split('rows="""')[1].split('"""')[0].split()
    assert len(table) == 256
    operands = {
        "": "", "acc": "a", "imm": "#$47", "zp": "$47",
        "zpx": "$47,x", "zpy": "$47,y", "abs": "$3147",
        "ax": "$3147,x", "ay": "$3147,y", "ix": "($47,x)",
        "iy": "($47),y", "ind": "($3147)", "zi": "($47)",
        "ai": "($3147,x)",
    }
    source, expected = [], bytearray()
    for opcode,row in enumerate(table):
        if row == "-":
            continue
        name, _, mode = row.partition(".")
        expected.append(opcode)
        if mode in ("rel","bit"):
            if mode=="bit":
                expected.append(0x47)
            expected.append(0)  # branch to the very next instruction
            arg = ("$47," if mode=="bit" else "") + str(len(expected))
        else:
            arg = operands[mode]
            if "$" in arg:
                expected.append(0x47)
            if "$31" in arg:
                expected.append(0x31)
        source.append((name.upper() if opcode%2 else name)+" "+arg)
    print("Opcodes",len(source),"bytes",len(expected),flush=True)
    return "\n".join(source).encode(),expected


def main():
    deps,banks,image=sys.argv[1:]
    asm,expected=opcodes()
    disk=Volume(bytearray(Path(image).read_bytes()))
    disk.file(2,"modes.s",asm,0o100644)
    # The #include crosses the 511-byte reader boundary. Each child
    # overwrites the same input buffer. Check the final unterminated line.
    disk.file(2,"inner.h",b"#define LEFT 37\n",0o100644)
    disk.file(2,"outer.h",b'#include "inner.h"\n#define RIGHT 5\n',0o100644)
    src=b"\n"*505+b'#include "outer.h"\nmain(){if(LEFT+RIGHT==42)puts("NEST OK");return 0;}'
    disk.file(2,"nested.c",src,0o100644)
    disk.file(2,"huge.c",b"char a[8200];main(){return 0;}\n",0o100644)
    # Both symbols may occur in old hand-written X80 objects. Without
    # the PCC startup, the public entry must still be _main.
    legacy = b".globl _main,_xstart\n_xstart: lda #1\nrts\n_main: lda #0\nrts\n"
    disk.file(2,"legacy.s",legacy,0o100644)
    probe=r"""
        await until('as -o modes.o modes.s','OBJECT BYTES');
        await until('cc -std=kr -o nested nested.c','OBJECT BYTES');
        await until('nested','NEST OK');
        await until('cc -kr -mbrk -o failed huge.c','ld: BRK needs classic startup');
        // Compare both -S paths to direct compilation and explicitly
        // exercise command-line option order through ccmode.
        await until('cc -kr -S nested.c','');
        await until('cc -std=kr -O0 -O -S -o opt.s nested.c','');
        await until('cc -kr -O -O0 -S -o old.s nested.c','');
        await until('as -o old.o old.s','OBJECT BYTES');
        await until('cc -mbrk -o original old.o','');
        await until('original','NEST OK');
        await until('as -o n.o nested.s','OBJECT BYTES');
        await until('cc -mbrk -o check n.o','');
        await until('check','NEST OK');
        await until('as -o legacy.o legacy.s','OBJECT BYTES');
        await until('ld -X -o legacy legacy.o','');
        await until('fsck','FSCK OK');
        fs.writeFileSync('post.po', Buffer.from((await sp.getBinary(1)).data));
        return null;
    """
    js=Path("tests/test-apple2js.cjs").read_text()
    mark="else await until('','Cards: last scan');"
    assert js.count(mark)==1
    with tempfile.TemporaryDirectory() as work:
        w=Path(work)
        (w/"deps").symlink_to(Path(deps).resolve())
        (w/"boot.cjs").write_text(js.replace(mark,mark+probe))
        (w/"test.po").write_bytes(disk.data)
        env=dict(os.environ,BANKS=banks,TIMER="2",MB_SLOT="1",INIT_TEST="1",IMAGE=str(w/"test.po"))
        subprocess.run(["node","boot.cjs","--console"],cwd=w,env=env,check=True)
        after=Volume(bytearray((w/"post.po").read_bytes()))
    root=after.entries(2)
    assert "failed" not in root
    assert not {".pcc.o", ".pcc.s", ".c2.s"} & after.entries(root["tmp"]).keys()
    assert after.bytes(root["nested.s"]) == after.bytes(root["opt.s"])
    assert after.bytes(root["old.s"]) != after.bytes(root["nested.s"])
    assert after.bytes(root["legacy"])[16:19]==bytes([0x4c,0x06,0x80])
    obj=after.bytes(root["modes.o"])
    assert int.from_bytes(obj[2:4],"little")==len(expected)
    assert obj[16:16+len(expected)]==expected
    assert after.bytes(root["nested"])==after.bytes(root["check"])
    print("PASS opcodes, nested includes, BRK overflow, -S and direct link equivalence")


if __name__=="__main__":
    main()
