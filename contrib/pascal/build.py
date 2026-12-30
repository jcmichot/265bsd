"""Build the Pascal drivers and individual X80 compiler passes."""

import sys, subprocess
from pathlib import Path

bsd, out = map(lambda x: Path(x).resolve(), sys.argv[1:])
out.mkdir(parents=True, exist_ok=True)
# Staging puts the kernel headers and host tools in the build root.
source_tree = (bsd / "kernel-src/sys.h").is_file()
sys.path.insert(0, str(bsd / "tools" if source_tree else bsd))
from aout import image


def run(*args):
    subprocess.run(args, check=True)


x = bsd / "x80"


def assemble(source, name):
    obj = out / (name + ".o")
    if source.suffix == ".c":
        run(
            "cc65",
            "-t",
            "none",
            "--cpu",
            "65c02",
            "-Os",
            *(["-D", "BSD65_SOURCE_TREE"] if source_tree else []),
            "-D",
            "PASCAL_X80",
            "-I",
            x,
            source,
            "-o",
            out / (name + ".s"),
        )
        source = out / (name + ".s")
    run("ca65", source, "-o", obj)
    return obj


start = assemble(x / "start.s", "start")
lib = assemble(x / "lib.c", "lib")
for unit in (
    "pc",
    "pix",
    "pxp",
    "pasprof",
    "pasrt",
    "pasclean",
    "pascalc",
    "pasext",
    "pasxtype",
    "pasxgen",
    "pastype",
    "pasnum",
    "paswrap",
    "pasio",
    "paslayout",
    "pasdata",
    "pasflow",
    "pasparse",
    "pasbind",
    "pasgen",
    "paspost",
):
    # Leave room for recursive parsing and the software stack.
    wide = unit in ("pascalc", "pasgen", "pasxgen", "paslayout", "pasdata",
                    "pasbind", "pasnum", "pasxtype", "pastype", "pasparse")
    obj = assemble(Path(unit + ".c"), unit)
    raw = out / (unit + ".raw")
    linkmap = out / (unit + ".map")
    run(
        "ld65", "-C", x / ("x20.cfg" if wide else "x.cfg"), "-m", linkmap, "-o", raw, start, obj, lib, "none.lib"
    )
    (out / unit).write_bytes(image(raw.read_bytes(), 4, entry=0x7000 if wide else 0x8000))
    end = next(
        int(r.split()[2], 16)
        for r in linkmap.read_text().splitlines()
        if r.startswith("BSS ")
    )
    print(unit, (out / unit).stat().st_size, hex(end), 0xBFFF - end, "bytes after BSS")
# Derive both compile-and-run recipes from the normal driver.
recipe = Path("pc.mk").read_text()
(out / "pc.mk").write_text(recipe)
run_recipe = recipe.replace("echo PC DRIVER OK", "$(OUT)\n\trm $(OUT)\n\techo PIX OK")
(out / "pix.mk").write_text(run_recipe)
(out / "pxp.mk").write_text(
    run_recipe.replace("/lib/pasflow", "/lib/pasprof")
    .replace("poutput.o", "pprof.o").replace("flow f", "prof f")
    .replace("PIX OK", "PXP OK")
)
(out / "prof.c").write_text(
    Path("output.c").read_text() + Path("profile.c").read_text()
)

numeric = Path("pcnum.mk").read_text()
(out / "pcnum.mk").write_text(numeric)
(out / "pcfile.mk").write_text(numeric.replace("/lib/pnum.o", "/lib/pnumio.o"))

for kind in ("num", "file"):
    command = (out / ("pc" + kind + ".mk")).read_text()
    (out / ("pix" + kind + ".mk")).write_text(
        command.replace("echo PC DRIVER OK", "$(OUT)\n\trm $(OUT)\n\techo PIX OK")
    )

extended = (
    numeric.replace(
        "/lib/pastype $(SRC)",
        "/lib/pasext $(SRC) a xtype",
    )
    .replace("num raw", "xgen raw")
    .replace("pnum.o", "pplus.o")
)
(out / "pcplus.mk").write_text(extended)
(out / "pixplus.mk").write_text(
    extended.replace("echo PC DRIVER OK", "$(OUT)\n\trm $(OUT)\n\techo PIX OK")
)
