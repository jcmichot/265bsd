"""Install the Pascal commands, compiler passes and examples on a V7 volume."""

from pathlib import Path
from struct import pack


def print_library():
    """Index the two native modules so unused helpers take no X80 space."""
    def header(name, size):
        return pack("<14s4xBBHHH", name.encode(), 0, 0, 0o644, 0, size)

    index = bytearray()
    members = bytearray()
    for module, symbols in (("ptext", ("_ptext",)), ("pwprint", ("_pwset", "_pwprint"))):
        obj = (HERE / (module + ".obj")).read_bytes()
        for symbol in symbols:
            index.extend(pack("<14sH", symbol.encode(), 28 + 3*16 + len(members)))
        members.extend(header(module + ".o", len(obj)) + obj + bytes(len(obj) % 2))
    return pack("<H", 0o177545) + header("__.SYMDEF", len(index)) + index + members

HERE = Path(__file__).resolve().parent
DRIVERS = ("pc", "pix", "pxp")
PASSES = (
    "pasrt", "pasext", "pasxtype", "pasxgen", "pastype", "pasnum",
    "paswrap", "pasprof", "pasclean", "pascalc", "pasio", "paslayout",
    "pasdata", "pasflow", "pasparse", "pasbind", "pasgen", "paspost",
)
RUNTIME = (
    "prof.c", "parray.o", "pnum.o", "pplus.o", "pnumio.o", "pset.o",
    "pkey.o", "psetio.o", "pio.o", "preal.o", "pboth.o", "pend.o",
)
RECIPES = (
    "pc.mk", "pix.mk", "pxp.mk", "pcplus.mk", "pixplus.mk", "pcnum.mk",
    "pcfile.mk", "pixnum.mk", "pixfile.mk",
)


def install(volume, build=Path("out/pascal")):
    """Append only new files. Volume.file rejects unexpected name collisions."""
    root = volume.entries(2)
    lib = root["lib"]
    usr = root["usr"]
    man = volume.directory(volume.directory(usr, "man"), "man1")
    examples = volume.directory(volume.directory(usr, "local"), "pascal")
    for cmd in DRIVERS:
        volume.file(root["bin"], cmd, (build / cmd).read_bytes(), 0o101555)
        page = cmd + ".1"
        volume.file(man, page, (HERE / "man" / page).read_bytes(), 0o100444)
    for name in PASSES:
        volume.file(lib, name, (build / name).read_bytes(), 0o101555)
    # Staged native objects survive host builds without a guest bootstrap.
    for stem in ("poutput", "pprof"):
        volume.file(lib, stem + ".o", (HERE / (stem + ".obj")).read_bytes(), 0o100444)
    volume.file(lib, "pprint.a", print_library(), 0o100444)
    for name in RUNTIME + RECIPES:
        volume.file(lib, name, (build / name).read_bytes(), 0o100444)
    volume.file(lib, "poutput.c", (HERE / "output.c").read_bytes(), 0o100444)
    for source in sorted((HERE / "examples").glob("*.p")):
        volume.file(examples, source.name, source.read_bytes(), 0o100644)
    volume.file(examples, "README", (HERE / "README.md").read_bytes(), 0o100444)
    # Deliberately short component used by numshort.p's error path.
    volume.file(examples, "short.bin", b"1234567", 0o100444)
