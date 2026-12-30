"""Rebuild V7 K&R objects in a private Apple2js guest and verify their provenance.

Use --output for a new staging archive. Without it this tool checks the
existing archive, all three installed libc variants and their symbol indices.
No host compiler sees these C translation units.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess
import tempfile

from installbin import Volume

ROOT = Path(__file__).resolve().parents[1]
FUNCTIONS = "strlen strcpy strcmp strcat abs strncpy strncmp strncat atoi".split()
ARCHIVES = ("libc.a", "libcx.a", "libc32.a")
HEADER = struct.Struct("<14s4xBBHHH")
MAGIC = struct.pack("<H", 0o177545)


def read_file(disk, path):
    inode = 2
    for part in path.strip("/").split("/"):
        inode = disk.entries(inode)[part]
    return disk.bytes(inode)


def archive_members(data):
    """Walk PDP-11 ar headers and retain offsets for the ranlib check."""
    if data[:2] != MAGIC:
        raise ValueError("invalid V7 archive magic")
    pos = 2
    result = {}
    while pos < len(data):
        name, _, _, _, high, low = HEADER.unpack_from(data, pos)
        name = name.rstrip(b"\0").decode("ascii")
        size = high * 65536 + low
        start = pos + HEADER.size
        if name in result or start + size > len(data):
            raise ValueError(f"duplicate or truncated member {name}")
        result[name] = (pos, data[start:start+size])
        pos = start + size + size % 2
    if pos != len(data):
        raise ValueError("missing ar padding")
    return result


def verify_installed(disk, expected):
    for lib in ARCHIVES:
        records = archive_members(read_file(disk, "/lib/" + lib))
        index = records["__.SYMDEF"][1]
        entries = list(struct.iter_unpack("<14sH", index))
        symbols = {k.rstrip(b"\0").decode("ascii"): pos for k, pos in entries}
        assert len(entries) == len(symbols) == len(records) - 1
        for name, obj in expected.items():
            pos, blob = records[name + ".o"]
            assert symbols["_" + name] == pos, (lib, name, "wrong offset")
            assert blob == obj, (lib, name, "stale object")
        print(lib, len(symbols), "members, nine matching objects and offsets")


# Match /lib/c2's actual entry bytes on each exec. Do not infer use of the
# optimizer from a successful link or the presence of -O on the command line.
PROBE = r"""
    const units = JSON.parse(process.env.V7_UNITS);
    for(const name of units) {
        const cmd = 'cc -kr -O -c -o '+name+'.o /usr/src/v7/libc/'+name+'.c';
        c2Entries = 0;
        const before = cpu.getCycles();
        await until(cmd,'');
        const result = screen().split('# '+cmd+'\n').at(-1).trim();
        assert.match(result,/^OBJECT BYTES [0-9]+\s+# _$/);
        assert.equal(c2Entries,1,cmd+' did not pass through c2 exactly once');
        console.log(name, 'c2='+c2Entries, 'cycles='+ (cpu.getCycles()-before),
                    result.split('\n')[0]);
    }
    // Keep commands short enough for the native console.
    for(let i=0;i<units.length;i+=4){
        const args=units.slice(i,i+4).map(n=>n+'.o').join(' ');
        await until('ar rc v7native.a '+args,'');
        await until('echo $?','');
        assert.equal(screen().split('# echo $?\n').at(-1).trim(),'0\n# _');
    }
    await until('fsck','FSCK OK');
    fs.writeFileSync('post.po', Buffer.from((await sp.getBinary(1)).data));
    return null;
"""


def compile_guest(args, disk):
    for name in FUNCTIONS:
        source = (ROOT / "pcc65/usr/src/libc/gen" / (name + ".c")).read_bytes()
        assert source == read_file(disk, "/usr/src/v7/libc/" + name + ".c"), name
    optimizer = read_file(disk, "/lib/c2")
    assert struct.unpack_from("<H", optimizer, 10)[0] == 0x8000
    signature = json.dumps(list(optimizer[16:48]))
    hook = """
    let c2Entries=0;
    const c2Code=%s;
    function step(){
        if(cpu.getPC()===0x8000 && c2Code.every((b,i)=>cpu.read(0x8000+i)===b))
            c2Entries++;
    """ % signature
    script = (ROOT / "tests/test-apple2js.cjs").read_text()
    boot = "else await until('','Cards: last scan');"
    assert script.count(boot) == script.count("function step(){") == 1
    script = script.replace("function step(){", hook).replace(boot, boot + PROBE)
    with tempfile.TemporaryDirectory() as work:
        folder = Path(work)
        (folder / "deps").symlink_to(args.deps.resolve())
        (folder / "boot.cjs").write_text(script)
        (folder / "private.po").write_bytes(disk.data)
        env = dict(os.environ, BANKS=str(args.banks), TIMER="2", MB_SLOT="1",
                   INIT_TEST="1", V7_UNITS=json.dumps(FUNCTIONS),
                   IMAGE=str(folder / "private.po"))
        subprocess.run(["node", "boot.cjs", "--console"], cwd=folder, env=env,
                       check=True, timeout=1800)
        return Volume((folder / "post.po").read_bytes())


def extract_objects(disk):
    records = archive_members(read_file(disk, "/v7native.a"))
    assert list(records) == [name + ".o" for name in FUNCTIONS]
    objects = {}
    for name in FUNCTIONS:
        obj = records[name + ".o"][1]
        assert obj == read_file(disk, name + ".o")
        magic, text, data, bss, syms, entry, reloc, flags = struct.unpack_from("<8H", obj)
        assert magic == 0o407 and flags & 128 and text and not entry
        assert len(obj) == 16 + text + data + reloc + syms
        table = obj[-syms:]
        assert table[-6:-2] == b"N65!"
        assert len(table) == 6 + 16 * int.from_bytes(table[-2:], "little")
        definitions = [symbol.rstrip(b"\0") for _, kind, symbol in
                       struct.iter_unpack("<Hc13s", table[:-6]) if kind == b"T"]
        assert definitions == [("_" + name).encode()], (name, definitions)
        objects[name] = obj
    return objects


def canonical(objects):
    # Keep every object byte intact. Normalize only archive metadata, as
    # guest ar copies timestamps and file modes from the individual inodes.
    data = bytearray(MAGIC)
    for name, obj in objects.items():
        data.extend(HEADER.pack((name + ".o").encode(), 0, 0, 0o644, 0, len(obj)))
        data.extend(obj)
        if len(obj) & 1:
            data.append(0)
    return bytes(data)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("deps", type=Path)
    parser.add_argument("image", type=Path)
    parser.add_argument("--banks", type=int, default=1, choices=(1, 3, 7, 15, 31, 63))
    parser.add_argument("--output", type=Path, help="write a new staging file instead of verifying")
    args = parser.parse_args()
    disk = Volume(args.image.read_bytes())
    objects = extract_objects(compile_guest(args, disk))
    archive = canonical(objects)
    if args.output:
        with args.output.open("xb") as target:
            target.write(archive)
    else:
        assert archive == (ROOT / "pcc65/v7native.a").read_bytes()
        verify_installed(disk, objects)
    print("v7native.a", len(archive), "bytes", hashlib.sha256(archive).hexdigest())


if __name__ == "__main__":
    main()
