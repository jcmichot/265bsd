"""Differential native assembler checks on a private Apple2js disk.

Run with DEPS AUX_BANKS IMAGE REPORT.json. Supply --reference OLD.json
to check every byte of the emitted objects and all error messages.
"""
import argparse
import ast
import base64
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from installbin import Volume


def all_opcodes():
    """Use the W65C02 source matrix without executing the table generator."""
    tree = ast.parse((ROOT / "x80/opcodes.py").read_text())
    matrix, = [node.value for node in ast.walk(tree) if isinstance(node, ast.Constant)
               and isinstance(node.value, str) and "ora.ix" in node.value]
    assert len(matrix.split()) == 256
    lines = []
    code = bytearray()
    for opcode, descriptor in enumerate(matrix.split()):
        if descriptor == "-":
            continue
        name, _, mode = descriptor.partition(".")
        pc = len(code)
        operand = {
            "": "", "imp": "", "acc": "A", "imm": "#$12", "zp": "$12",
            "zpx": "$12,x", "zpy": "$12,Y", "abs": "$3412", "ax": "$3412,X",
            "ay": "$3412,y", "ix": "($12,x)", "iy": "($12),Y", "ind": "($3412)",
            "zi": "($12)", "ai": "($3412,X)", "rel": str(pc+2),
            "bit": "$12," + str(pc+3)
        }[mode]
        lines.append((name.upper() if opcode % 2 else name) + " " + operand)
        code.append(opcode)
        if mode == "rel":
            code.append(0)
        elif mode == "bit":
            code.extend((0x12, 0))
        elif mode not in ("", "imp", "acc"):
            code.append(0x12)
            if "$3412" in operand:
                code.append(0x34)
    return "\n".join(lines), bytes(code)


def cases():
    # Keep one full relocation page, a partial page and a large case
    # crossing the symbol index high-byte boundary.
    opcodes, code = all_opcodes()
    valid = {
        "opall": opcodes,
        "asnum": """.byte 0,1,-1,-128,255,0xff,$FF,%11111111,'Z'
.word 0,65535,$FfFf,0xFfff,%1111111111111111,-1
.word 65535+1,0-1,000001
.byte <$abcd,>$abcd
""",
        "asmix": """; full line
.text
.global _start
.equ value, $1a
    _start:\tLDA #value   sta 32  INX ; multiple instructions
    AdC #3\r
    BRA next
    .byte 'a'
next: JSR sub  RTS
sub: asl A rts ; no more code
.data
.ascii "hello;world"
.asciz "x\\ny"
.align 4
.bss
.comm buffer,100
""",
        "asinc": 'nop\n.include "aschild.i"\nlda #9  rts',
        "aslong": ";" + "s" * 590 + "\n" + "nop " * 135 + "; omit\n rts",
        "asback": "here: .space 126\nbra here\nbra done\n.space 127\ndone: rts\n",
        "asext": ".extern ext\nlda #<ext+7\nldx #>ext-1\njsr ext\n.word ext+8",
        "asfull": "start: nop\n" + ".word start\n" * 85,
        "aspage": "start: nop\n" + ".word start\n" * 86,
        "asbig": "".join(f"s{i}: .word s{(i+1)%270}+1\n" for i in range(270)),
    }
    include = {"aschild.i": 'lda #1\n.include "asleaf.i"\nsta $12\n',
               "asleaf.i": "lda #2\n"}
    invalid = {
        "baddec": (".word 65536", "number"),
        "badhex": (".word $10000", "number"),
        "badbin": (".word %10000000000000000", "number"),
        "baddigit": (".word %12", "number"),
        "badzero": (".word $", "number expected"),
        "badbyte": (".byte 256", "byte range"),
        "badneg": ("lda #-129", "byte range"),
        "badmode": ("sta #1", "opcode or addressing"),
        "badop": ("xyz #1", "opcode or addressing"),
        "badreg": ("lda 10,q", "index"),
        "badlong": ("abcdefghijklm: rts", "name >12"),
        "baddup": ("foo: nop\nfoo: rts", "duplicate"),
        "badundef": ("jsr absent", "undefined symbol"),
        "badrange": ("bra done\n.space 128\ndone: rts", "branch range"),
        "badback": ("here: .space 127\nbra here", "branch range"),
        "badinc": ('.include "badinc.s"\n', "include cycle"),
        "badrel": ("here: .byte here", "relocation"),
        "badnul": ("nop\x00rts\n", "binary input"),
        "badsec": (".bss\n.byte 1", "initialized bss"),
        "badalign": (".align 0", "alignment")
    }
    return valid, include, invalid, code


PROBE = r"""
    const results={};
    for (const [name,error] of Object.entries(CASES)) {
        const cmd='as -o '+name+'.o '+name+'.s';
        const start=cpu.getCycles();
        await until(cmd,'');
        const cycles=cpu.getCycles()-start;
        const output=screen().split('# '+cmd+'\n').at(-1).split('\n# _')[0].trim();
        console.log(name,cycles,output);
        if (error) {
            assert.match(output,/^as: line /);
            assert.ok(output.includes(error),output);
        } else {
            assert.match(output,/^OBJECT BYTES /);
        }
        results[name]={cycles,output};
    }
    await until('fsck','FSCK OK');
    fs.writeFileSync('ready.po',Buffer.from((await sp.getBinary(1)).data));
    fs.writeFileSync('report.json',JSON.stringify(results));
    return null;
"""


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("deps", type=Path)
    parser.add_argument("banks", type=int)
    parser.add_argument("image", type=Path)
    parser.add_argument("report", type=Path)
    parser.add_argument("--reference", type=Path)
    parser.add_argument("--sectors", action="store_true",
                        help="Exercise output, source and relocation boundaries")
    parser.add_argument("--standalone", action="store_true",
                        help="Check direct executable creation and cleanup")
    args = parser.parse_args()
    valid, include, invalid, code = cases()
    if args.sectors:
        # The object header occupies 16 bytes, the empty symbol trailer
        # six more bytes. Exercise both exact and partial block flushes.
        valid = {f"text{size}": f".space {size}"
                 for size in (489,490,491,495,496,497,1001,1002,1003)}
        valid.update({f"rel{n}": "x: nop\n"+".word x\n"*n
                      for n in (169,170,171)})
        valid.update({f"src{n}": ";"+"q"*(n-2)+"\nrts"
                      for n in (255,256,257,511,512,513,1536)})
        valid["zeros"] = ".word "+"0"*520+"65535"
        valid["mixed"] = ".extern a,b\n.equ c,42\na: lda #c\n.word b+3\n.comm d,20"
        valid["modes"] = "Lda #1 StA $02 BrA here\nhere: rTs"
        invalid = {"badbits": ("bbs8 $23,0", "opcode"),
                   "badname": ("bbr $34,0", "opcode"),
                   "badlong": ("lda #"+("0"*510)+"65536", "number")}
        include = {}
    if args.standalone:
        valid,invalid={},{}
        include = {"demo.s": "lda #65 jsr $0300",
                   "large.s": "lda #66 jsr $0300 jmp $0306 .space 1024",
                   "bad.s": ".space 1024 lda #256"}
    disk = Volume(bytearray(args.image.read_bytes()))
    digest = hashlib.sha256(disk.data).hexdigest()
    checks = dict.fromkeys(valid, "")
    files = dict(include)
    for name, source in valid.items():
        files[name + ".s"] = source
    for name, (source, error) in invalid.items():
        files[name + ".s"] = source
        checks[name] = error
    for name, source in files.items():
        disk.file(2, name, source.encode("ascii"), 0o100644)
    script = (ROOT / "tests/test-apple2js.cjs").read_text()
    boot = "else await until('','Cards: last scan');"
    assert script.count(boot) == 1
    probe=PROBE.replace("CASES", json.dumps(checks))
    if args.standalone:
        cmds=r"""
    await until("as demo.s demo","NATIVE BYTES");
    await until("run demo","\nA\n");
    await until("as large.s large","NATIVE BYTES");
    await until("run large","\nB\n");
    await until("as bad.s bad","byte range");
    """
        probe=probe.replace("const results={};","const results={};"+cmds)
    script = script.replace(boot, boot + probe)
    with tempfile.TemporaryDirectory() as work:
        folder = Path(work)
        (folder / "deps").symlink_to(args.deps.resolve())
        (folder / "runner.cjs").write_text(script)
        (folder / "private.po").write_bytes(disk.data)
        env = dict(os.environ, BANKS=str(args.banks), TIMER="0", MB_SLOT="0",
                   INIT_TEST="1", IMAGE=str(folder / "private.po"))
        subprocess.run(["node", "runner.cjs", "--console"], cwd=folder, env=env, check=True)
        results = json.loads((folder / "report.json").read_text())
        final = Volume((folder / "ready.po").read_bytes())

    entries = final.entries(2)
    if args.standalone:
        assert "bad" not in entries
        for name in ("demo","large"):
            raw=final.bytes(entries[name])
            assert raw
            results[name]={"output":name,"object":base64.b64encode(raw).decode("ascii")}
        print("PASS standalone output and partial-file cleanup")
    for name in invalid:
        assert name + ".o" not in entries, name
    for name in valid:
        raw = final.bytes(entries[name + ".o"])
        header = struct.unpack_from("<8H", raw)
        assert header[0] == 0o407 and header[7] & 128, name
        results[name]["object"] = base64.b64encode(raw).decode("ascii")
        if name.startswith("text"):
            assert len(raw) == int(name[4:])+22
            assert not any(raw[16:-6])
        if name == "opall":
            assert header[1] == len(code) and raw[16:16+len(code)] == code
        if name == "asbig":
            assert b"N65!" == raw[-6:-2] and int.from_bytes(raw[-2:], "little") == 270
    if args.reference:
        old = json.loads(args.reference.read_text())["cases"]
        assert old.keys() == results.keys()
        for name, result in results.items():
            assert old[name]["output"] == result["output"], name
            assert old[name].get("object") == result.get("object"), name
        print("PASS diagnostics and object byte comparison")
    args.report.write_text(json.dumps(dict(image_sha256=digest, cases=results), indent=2) + "\n")
    if not args.standalone:
        print("PASS", len(valid), "objects and", len(invalid), "diagnostics")


if __name__ == "__main__":
    main()
