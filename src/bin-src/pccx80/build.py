"""Build the native PCC X80 startup and foreground libc after x80/mklib.py.

Native cc -mx80 selects the equivalent of
    ld -X /lib/crtx80.o user.o /lib/libcx.a -o prog
The kernel owns the standard screen and staged shell pipes. Programs can
also use the pure computation, string and caller-owned arena helpers here.
Choose BRK when heap syscalls, file descriptors or child processes are needed.
"""
from pathlib import Path
from struct import pack, pack_into, unpack_from
from subprocess import run
from tempfile import TemporaryDirectory

OUT = Path('out')
SOURCE = Path(__file__).parent
AR_MAGIC = pack('<H', 0o177545)
EXTERNAL = 0x2000


def linked(work, base, external):
    """Resolve the single external to a reserved address above the module."""
    config, raw, names = (work / f'module.{s}' for s in ('cfg', 'bin', 'lbl'))
    config.write_text(f"""
        MEMORY {{ APP: start = ${base:04x}, size = ${EXTERNAL:04x}, file = %O; }}
        SEGMENTS {{ CODE: load = APP, type = ro; }}
    """)
    run(['ld65', '-C', config, '-D', f'{external}={base + EXTERNAL}',
         '-Ln', names, '-o', raw, work/'module.o'], check=True)
    offsets = {name.lstrip('.'): int(value, 16) - base
               for _, value, name in map(str.split, names.read_text().splitlines())}
    return raw.read_bytes(), offsets


def module(source, exports, external):
    """Encode PCC's relocatable 0407 object layout as consumed by x80/ld.c."""
    base = 0x4000
    with TemporaryDirectory() as directory:
        work = Path(directory)
        run(['ca65', SOURCE/source, '-o', work/'module.o'], check=True)
        code, labels = linked(work, base, external)
        shifted, moved = linked(work, base + 256, external)
        check, _ = linked(work, base + 17, external)
    assert labels == moved and labels[exports[0]] == 0
    assert len(shifted) == len(code)
    # A shift of one page changes only the high byte of an absolute word.
    # Replay every fixup at a non-page origin to reject split operands.
    body, replay, reloc = bytearray(code), bytearray(code), bytearray()
    for i, (before, after) in enumerate(zip(code, shifted)):
        if before == after:
            continue
        assert i and after == before + 1
        pos = i - 1
        offset = unpack_from('<H', code, pos)[0] - base
        if offset >= EXTERNAL:
            index, addend = len(exports), offset - EXTERNAL
        else:
            assert 0 <= offset < len(code)
            index, addend = 0, offset
        body[pos:pos+2] = bytes(2)
        pack_into('<H', replay, pos, base + 17 + offset)
        reloc += pack('<HBBH', pos, 0, index, addend)
    assert replay == check
    symbols = [(labels[name], b'T', name.encode()) for name in exports]
    symbols.append((0, b'U', external.encode()))
    names = b''.join(pack('<Hc13s', *item) for item in symbols)
    names += b'N65!' + pack('<H', len(symbols))
    header = pack('<8H', 0o407, len(body), 0, 0, len(names), 0, len(reloc), 128)
    return header + body + reloc + names


def library():
    """Select existing PCC members that need no BRK process or fixed data."""
    # Do not silently link a BRK syscall. In X80 the image itself may
    # occupy the BRK argument, heap and mailbox addresses at $9d00-$9fff.
    # Keep common dependencies together in the first 32 records read by ld.
    safe = """
        puts putchar printf getchar puts80 strlen strcpy strcmp strcat abs atoi
        mul16 lt16 gt16 le16 ge16 eq16 ne16 inv16 not16 div16 mod16 indcall
        memcpy memset memcmp strchr strncpy strncmp strncat shr16 shl16
        fastinit fastalloc fastmark fastrelease index rindex swab ltol3 l3tol atol
        setjmp longjmp utoa strtoul isalpha isupper islower isdigit isxdigit
        isspace ispunct isalnum isprint iscntrl toupper tolower bfread bfwrite
        ult16 ugt16 ule16 uge16 udiv16 umod16 ushr16 strrchr strstr
    """.split()
    safe.extend(f'w{i}' for i in range(38))
    archive = (OUT/'libc.a').read_bytes()
    assert archive[:2] == AR_MAGIC and archive[2:11] == b'__.SYMDEF'
    size = unpack_from('<H', archive, 26)[0]
    objects = {}
    for pos in range(28, 28 + size, 16):
        name, off = unpack_from('<14sH', archive, pos)
        symbol = name.rstrip(b'\0').decode()
        length = unpack_from('<H', archive, off + 24)[0]
        objects[symbol] = archive[off:off + 26 + length + (length & 1)]

    import runpy
    io = module("dbio.s", ["_dbreset", "_dbbyte"], "_x80api")
    for name, obj in runpy.run_path("pcc65/accounts/archive.py")["accounts"](io):
        safe.append(name)
        header = pack('<14s4xBBHHH', (name+'.o').encode(), 0, 0, 0o644, 0, len(obj))
        objects['_'+name] = header + obj + bytes(len(obj) & 1)

    reader = module('getchar.s', ['_getchar'], '_x80api')
    header = pack('<14s4xBBHHH', b'getchar.o', 0, 0, 0o644, 0, len(reader))
    objects['_getchar'] = header + reader + bytes(len(reader) & 1)
    directory, members = bytearray(), bytearray()
    start = 28 + 16 * len(safe)
    for name in safe:
        symbol = '_' + name
        directory += pack('<14sH', symbol.encode(), start + len(members))
        members += objects[symbol]
    result = archive[:26] + pack('<H', len(directory)) + directory + members
    (OUT/'libcx.a').write_bytes(result)


if __name__ == '__main__':
    startup = module('start.s', ['_xstart', '_exit', '_x80api'], '_main')
    (OUT/'crtx80.o').write_bytes(startup)
    library()
