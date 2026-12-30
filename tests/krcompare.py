"""Check 65C02 codegen against both known results and native cc -O0.

Run python3 tests/krcompare.py DEPS AUX_BANKS IMAGE from the source root.
A private boot disk is used for both builds. Set --baseline for older
images without -O0 to check just the original generator's results.
"""
import argparse
import os
from pathlib import Path
import subprocess
import sys
import tempfile

TESTS = Path(__file__).resolve().parent
sys.path.insert(0, str(TESTS.parent / "tools"))
from installbin import Volume


# Avoid signed overflow in the C expressions themselves. The CPU's SBC
# used to compare opposite signs, however, must account for V and N.
SOURCE = b"""
typedef unsigned int word;
int g;
char c;

order(a,b)
int a,b;
{
    if (a >= b) return 1;
    if (b <= a) return 2;
    if (a > b) return 3;
    if (b < a) return 4;
    if (a < b && b > a && b >= a && a <= b) return 0;
    return 5;
}

step()
{
    int a, v;
    a = 255;
    v = a++;
    if (v != 255 || a != 256) return 1;
    if (--a != 255 || a != 255) return 2;
    if (++a != 256 || a != 256) return 3;
    if (a-- != 256 || a != 255) return 4;
    g = 512;
    if (g-- != 512 || g != 511) return 5;
    c = 255;
    if (c++ != 255 || c != 0) return 6;
    a = g + 1;
    a -= 255;
    a += g;
    if (a != 768 || c != 0 || g != 511) return 7;
    return 0;
}

arithmetic()
{
    word u;
    int a, m;
    a = -513;
    if (a / 4 != -128 || a % 4 != -1) return 1;
    if (a >> 1 != -257 || a >> 8 != -3) return 2;
    if (a / 8 != -64 || a % 8 != -1) return 8;
    a = -512;
    if (a % 8 || a / 8 != -64) return 9;
    if ((a && 9) != 1 || (a || 0) != 1 || (0 || 0)) return 10;
    a = 127;
    if (a << 8 != 32512 || a * 8 != 1016) return 3;
    m = 193;
    if (a * m != 24511) return 4;
    u = 65281;
    if (u / 256 != 255 || u % 256 != 1) return 5;
    if (u >> 8 != 255 || u / 3 != 21760 || u % 3 != 1) return 6;
    if (u < 32767 || u <= 32767 || u > 65535) return 7;
    return 0;
}

mix(a,b,d)
int a,b,d;
{
    return a * 3 + b * 5 - d;
}

alias()
{
    int a[4], *p, *q, n;
    char b;
    b = 23;
    p = a;
    q = p;
    *p++ = 255;
    *p++ = 17;
    *p = 31;
    if (p - q != 2 || *q != 255) return 1;
    ++*q;
    if (a[0] != 256 || *--p != 17) return 2;
    n = mix(mix(*q,b,g),a[1],mix(a[2],g,b));
    if (n != -1424) return 3;
    if (b != 23 || a[2] != 31 || g != 511) return 4;
    return 0;
}

main()
{
    if (order(-32767,32767) || order(-1,32767) || order(0,256))
        puts("ORDER");
    else if (step()) puts("STEP");
    else if (arithmetic()) puts("MATH");
    else if (alias()) puts("ALIAS");
    else puts("KR EDGE PASS");
    return 0;
}
"""


PROBE = r"""
    async function checked(cmd) {
        await until(cmd,'');
        const lines=screen().split('\n'), pos=lines.lastIndexOf('# '+cmd);
        assert.ok(pos>=0,screen());
        const result=lines.slice(pos+1,-1).join('\n').trim();
        console.log(cmd,result);
        return result;
    }
    const builds=process.env.BASELINE ? [['base','']] : [['raw','-O0 '],['opt','']];
    for (const [exe,flags] of builds) {
        const build=await checked('cc '+flags+'-o '+exe+' edge.c');
        assert.match(build,/OBJECT BYTES/);
        assert.doesNotMatch(build,/ERROR|FAIL|\b(?:cc|pcc|c2|ld|ld32|as):/i);
        assert.strictEqual(await checked(exe),'KR EDGE PASS');
    }
    assert.strictEqual(await checked('fsck'),'FSCK OK');
    fs.writeFileSync('ready.po',Buffer.from((await sp.getBinary(1)).data));
    return null;
"""


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("deps", type=Path)
    parser.add_argument("banks", type=int)
    parser.add_argument("image", type=Path)
    parser.add_argument("--baseline", action="store_true")
    args = parser.parse_args()
    disk = Volume(bytearray(args.image.read_bytes()))
    disk.file(2, "edge.c", SOURCE, 0o100644)
    script = (TESTS / "test-apple2js.cjs").read_text()
    boot = "else await until('','Cards: last scan');"
    assert script.count(boot) == 1
    script = script.replace(boot, boot + PROBE)
    with tempfile.TemporaryDirectory() as work:
        folder = Path(work)
        (folder / "deps").symlink_to(args.deps.resolve())
        (folder / "boot.cjs").write_text(script)
        (folder / "private.po").write_bytes(disk.data)
        env = dict(os.environ, BANKS=str(args.banks), TIMER="2", MB_SLOT="1",
                   INIT_TEST="1", BASELINE="1" if args.baseline else "",
                   IMAGE=str(folder / "private.po"))
        subprocess.run(["node", "boot.cjs", "--console"], cwd=folder, env=env,
                       check=True, timeout=600)
        ready = Volume((folder / "ready.po").read_bytes())
        if not args.baseline:
            # Do not let a no-op optimizer silently satisfy the test.
            raw, opt = [ready.bytes(ready.entries(2)[n]) for n in ("raw", "opt")]
            assert raw[16:] != opt[16:]
            print("PASS", (args.banks + 1) * 64, "KiB", len(raw), "->", len(opt), "bytes")


if __name__ == "__main__":
    main()
