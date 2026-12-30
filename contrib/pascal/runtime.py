"""Pack the fixed first runtime object and last address marker for native ld."""

from struct import pack
from pathlib import Path
import subprocess, sys

bsd, out = map(Path, sys.argv[1:3])


def run(*args):
    subprocess.run(args, check=True)


cfg = (
    (bsd / "x80/x.cfg")
    .read_text()
    .replace("start=$8000,size=$4000", "start=$8003,size=$3FFD")
)
(out / "array.cfg").write_text(cfg)
run(
    "cc65",
    "-t",
    "none",
    "--cpu",
    "65c02",
    "-Os",
    "-g",  # Keep private function labels for the cycle profiler.
    *(["-D", "BSD65_SOURCE_TREE"] if (bsd / "kernel-src/sys.h").is_file() else []),
    *sys.argv[3:],
    "-I",
    bsd / "x80",
    "array.c",
    "-o",
    out / "rt.s"
)
for unit, source in [("rt", out / "rt.s"), ("gate", "array.s")]:
    run("ca65", *sys.argv[3:], source, "-o", out / (unit + ".o"))
run(
    "ld65",
    "-C",
    out / "array.cfg",
    "-Ln",
    out / "labels",
    "-o",
    out / "rt.raw",
    out / "gate.o",
    out / "rt.o",
    "none.lib",
)
labels = {
    s[2].lstrip("."): int(s[1], 16)
    for s in (line.split() for line in (out / "labels").read_text().splitlines())
}


def obj(name, code, symbols, reloc=b"", bss=0):
    trailer = b"".join(
        pack("<Hc13s", offset, kind, sym.encode()) for offset, kind, sym in symbols
    )
    trailer += b"N65!" + pack("<H", len(symbols))
    (out / name).write_bytes(
        pack("<8H", 0o407, len(code), 0, bss, len(trailer), 0, len(reloc), 128)
        + code
        + reloc
        + trailer
    )


code = (out / "rt.raw").read_bytes()
assert labels["_body"] == 0x8003 and labels["_image_end"] == 0x8006
symbols = [(0, b"U", "_pasbody"), (0, b"U", "_pend")]
extra = (
    ["_z" + str(i) for i in [*range(10, 20), *range(90, 95)]]
    if "TEXTIO" in sys.argv
    else []
)
extra += ["_z" + str(i) for i in range(31, 39)]
if "SETLIB" in sys.argv:
    extra += ["_z" + str(i) for i in range(20, 31)]
if "MATHLIB" in sys.argv:
    extra += ["_z" + str(i) for i in [*range(40, 48), *range(50, 60)]]
outname = ["parray.o", "pio.o", "preal.o", "pboth.o"][
    int("TEXTIO" in sys.argv) + 2 * int("MATHLIB" in sys.argv)
]
if "SETLIB" in sys.argv:
    outname = "psetio.o" if "TEXTIO" in sys.argv else "pset.o"
if "KEYLIB" in sys.argv:
    outname = "pkey.o"
    extra.append("_z95")
exports = extra + [
    "_runpas",
    "_pnew",
    "_pmark",
    "_pdrop",
    "_pstore",
    "_pcheck",
    "_pload",
    "_z1",
    "_z2",
    "_z3",
]
if "NUMERIC" in sys.argv:
    exports = "_runpas _pnew _pcheck _pdrop _get2 _get4 _put2 _put4 _ncopy _copylen _startargs _argtwo _argfour".split()
    outname = "pnum.o"
    if "NUMFILE" in sys.argv:
        exports += "_nfsel _nfname _nfmode _nfeof _nfcheck _nfget _nfput".split()
        outname = "pnumio.o"
if "EXTNUM" in sys.argv:
    exports += "_dget _dvar _dpush _dpop _pd _pn _pf _xsinit".split()
    exports += ["_z" + str(i) for i in range(20, 31)]
    outname = "pplus.o"
for sym in exports:
    symbols.append((labels[sym] - 0x8003, b"T", "_main" if sym == "_runpas" else sym))
obj(
    outname,
    code,
    symbols,
    pack("<HBBH", 1, 0, 0, 0) + pack("<HBBH", 3, 0, 1, 1),
    labels["__BSS_RUN__"] + labels["__BSS_SIZE__"] - 0x8003 - len(code),
)
obj("pend.o", b"\0", [(0, b"T", "_pend")])
