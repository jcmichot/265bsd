"""Install the independent C89 front end and its passes in a V7 volume."""

from pathlib import Path
from struct import unpack_from


def install(volume):
    """Use the host build artifacts. Do not modify the K&R files or links."""
    result = Path("out/ansi/result")
    root = volume.entries(2)
    lib = root["lib"]

    def add(name, blob, mode=0o100444):
        if name in volume.entries(lib):
            raise ValueError(f"ANSI installation would replace /lib/{name}")
        volume.file(lib, name, blob, mode)

    def program(name, unit):
        blob = (result / (unit + ".aout")).read_bytes()
        magic, text, data, bss, syms, entry, reloc, flags = unpack_from("<8H", blob)
        if (magic, entry, flags) != (0o407, 0x8000, 4) or syms or reloc:
            raise ValueError(f"Invalid ANSI X80 executable: {unit}")
        if text + data + bss > 16384 or len(blob) != 16 + text + data:
            raise ValueError(f"Invalid ANSI X80 length: {unit}")
        add(name, blob, 0o101555)

    program("cca", "pcc")
    program("pcasig", "pcasig")
    for suffix in ("1", "16", "2", "frame", "g16", "pack", "rec", "types", "w", "x"):
        program("pca" + suffix, "pcc" + suffix)

    # These pages are fetched as raw code by the corresponding X80 pass.
    for suffix in ("2a", "2b", "2c", "g16a", "g16b", "g16c"):
        page = (result / ("pcc" + suffix + ".raw")).read_bytes()
        if not 0 < len(page) <= 0x0ca0:
            raise ValueError(f"Invalid ANSI generator page: {suffix}")
        add("pca" + suffix, page)
    stack = (result / "pcastack.raw").read_bytes()
    if len(stack) != 512:
        raise ValueError("Invalid ANSI parser page")
    add("pcastack", stack)
    add("pca.tbl", (result / "pcc.tbl").read_bytes())

    headers = volume.directory(volume.entries(root["usr"])["include"], "ansi")
    for header in sorted((Path(__file__).parent / "include").glob("*.h")):
        volume.file(headers, header.name, header.read_bytes(), 0o100444)
