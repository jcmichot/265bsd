"""Host linker. Consume real ld65 small o65 relocation records."""
from pathlib import Path
import argparse
import struct
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / 'bin-src/reloc'
HEADER = struct.Struct('<8H')
# Magic/version, application text, DATA, BSS, ZP, min heap, stack, count.
META = struct.Struct('<4s7H')
FIX = struct.Struct('<HBH')
STUB = 512
LIMIT = 0x9b00 - 0x8200


def require(ok, message):
    if not ok:
        raise ValueError(message)


def parse(raw):
    pos = 0

    def take(n):
        nonlocal pos
        require(pos+n <= len(raw), 'truncated o65')
        pos += n
        return raw[pos-n:pos]

    def word():
        return int.from_bytes(take(2), 'little')

    require(take(6) == b'\x01\0o65\0' and word() == 0x800, 'unsupported o65 mode')
    origin, text, db, data, bb, bss, zp, zsize, stack = struct.unpack('<9H', take(18))
    require(text and origin == 0 and db == text and bb == text+data and
            zp == 32 and zsize <= 64 and not stack, 'invalid segment layout')
    while (size := take(1)[0]):
        require(size >= 2, 'invalid option length')
        take(size-1)
    body = take(text+data)
    require(not word(), 'unresolved imports')
    records = []
    for start, length in ((0, text), (text, data)):
        at = start-1
        while (delta := take(1)[0]):
            if delta == 255:
                at += 254
                continue
            at += delta
            tag = take(1)[0]
            kind, seg = tag & 224, tag & 31
            width = 2 if kind == 128 else 1
            require(kind in (32,64,128) and seg in (2,3,4,5) and
                    at+width <= start+length, 'unsupported relocation')
            value = int.from_bytes(body[at:at+width], 'little')
            if kind == 64:
                value = value*256 + take(1)[0]
            if seg != 5:  # cc65 scratch registers stay fixed in ZP.
                records.append((at, kind, value))
    require(not word() and pos == len(raw), 'unexpected exports or trailing bytes')
    return body, text, data, bss, zsize, records


def inspect(blob):
    require(len(blob) >= 16, 'missing a.out')
    magic, t, d, b, symbols, entry, r, flags = HEADER.unpack_from(blob)
    require((magic, symbols, entry, flags) == (0o407,0,0x8000,1) and
            t > STUB and r >= META.size and len(blob) == 16+t+d+r and
            len(blob)-16 <= 7424, 'invalid 0407 layout')
    off = 16+t+d
    sig, text, data, bss, zp, heap, stack, count = META.unpack_from(blob, off)
    require(sig == b'R65A' and (text+STUB,data,bss) == (t,d,b) and
            zp <= 64 and b != 512 and stack and text+d+b+heap+stack <= LIMIT
            and r == META.size+count*FIX.size, 'invalid memory requirements')
    last = 0
    for at, kind, value in FIX.iter_unpack(blob[off+META.size:]):
        end = at + (2 if kind == 128 else 1)
        require(kind in (32,64,128) and last <= at and end <= text+d and
                not at < text < end, 'invalid fixup')
        last = end
    return dict(text=text, data=d, bss=b, zp=zp, heap=heap, stack=stack,
                records=count, resident=text+d+b+heap+stack)


def build(sources, heap, stack):
    with tempfile.TemporaryDirectory() as work:
        w = Path(work)
        def run(*cmd):
            subprocess.run(cmd, cwd=w, check=True)
        body,t,d,b,zp,records = scheduled(sources)
        room = LIMIT-len(body)-b-heap-stack
        require(room >= 0 and heap >= 0 and stack > 0, 'BRK memory budget exceeded')
        require(b != 512, '512-byte BSS reserved by MP1 kernel ABI')
        fixes = b''.join(FIX.pack(*record) for record in records)
        meta = META.pack(b'R65A',t,d,b,zp,heap,stack,len(records))
        defs = dict(LENGTH=len(body), ZEROS=b, ROOM=room, META=len(meta), RELOCS=len(fixes))
        run('ca65',*[f'-D{k}={v}' for k,v in defs.items()],SRC/'loader.s','-o','loader.o')
        run('ld65','-t','none','-o','loader','loader.o')
        hdr = HEADER.pack(0o407,STUB+t,d,b,0,0x8000,len(meta)+len(fixes),1)
        result = hdr+(w/'loader').read_bytes()+body+meta+fixes
        inspect(result)
        return result


def scheduled(sources):
    """Use a private assembly path even when multiple targets share a C file."""
    with tempfile.TemporaryDirectory() as work:
        w = Path(work)
        def run(*cmd):
            subprocess.run(cmd, cwd=w, check=True)
        objects = []
        for i, source in enumerate(sources):
            obj = w/f'{i}.o'
            source = Path(source).resolve()
            include = source.parent
            if source.suffix == '.c':
                asm = w/f'{i}.s'
                run('cc65','-t','none','--cpu','65c02','-Os','-I',include,'-o',asm,source)
                source = asm
            run('ca65','-t','none','--cpu','65c02','-I',include,'-o',obj,source)
            objects.append(obj)
        run('ld65','-C',SRC/'reloc.cfg','-o','app',*objects,'none.lib')
        return parse((w/'app').read_bytes())


def auto_image(sources, heap, stack, foreground=None, banked=None):
    """R65B contains only explicitly ABI-compatible implementations."""
    body,t,d,b,zp,records = scheduled(sources)
    require(0 <= heap <= 32768 and 0 < stack <= 2048, 'invalid memory declaration')
    require(len(body)+b+heap <= 32768, 'arena exceeded')
    fixes = b''.join(FIX.pack(*record) for record in records)
    meta = META.pack(b'R65B',t,d,b,zp,heap,stack,len(records))
    # A one-byte prefix keeps the legacy nonzero text invariant.
    text, data, bss, flags, prefix = 1,0,0,2049,b'\0'
    if foreground is not None:
        magic,text,data,bss,syms,entry,reloc,abi = HEADER.unpack_from(foreground)
        require((magic,syms,entry,reloc,abi)==(0o407,0,0x8000,0,4)
                and 0 < text and text+data+bss <= 16384
                and len(foreground)==16+text+data,'invalid foreground variant')
        flags |= 4
        prefix = foreground[16:]
    supervisor = pages = b''
    if banked is not None:
        magic,size,init,zeros,hi,entry,n,abi = HEADER.unpack_from(banked)
        require((magic,size,init,zeros,hi,entry,abi)==(0o407,4096,0,512,0,0x8000,1025)
                and n and not n%2048 and len(banked)==4112+n
                and banked[24:28]==b'BR32','invalid BRK32 implementation')
        supervisor,pages = banked[16:4112],banked[4112:]
    require(len(body)+b+heap+stack<=6912 or pages,'missing BRK32 implementation')
    trailer = meta+body+fixes+supervisor
    require(len(trailer)<=65535,'oversized descriptor')
    return HEADER.pack(0o407,text,data,bss,len(trailer),0x8000,len(pages),flags)+prefix+trailer+pages



def cheapest(sources, heap, stack, foreground=None, banked=None, mode='auto'):
    """Minimize load work without dropping an advertised entry convention.

    The canonical R65B builder checks the input variants and computes the
    memory contract. Resolve the records here only for a single fixed origin.
    """
    bundle = auto_image(sources, heap, stack, foreground, banked)
    if mode == 'runtime':
        return bundle
    if mode == 'foreground':
        require(foreground is not None, 'missing X80 entry')
        return foreground
    require(mode in ('auto', 'scheduled'), 'unknown entry contract')
    if mode == 'auto' and foreground is not None:
        return bundle  # a shell call and an execve must both work
    start = 16 + sum(HEADER.unpack_from(bundle)[1:3])
    _, text, data, bss, zp, heap, stack, count = META.unpack_from(bundle, start)
    if text + data + bss + heap + stack > 6912:
        return banked  # validated by auto_image
    start += META.size
    end = start + text + data
    body = bytearray(bundle[start:end])
    for offset, kind, addend in FIX.iter_unpack(bundle[end:end+count*FIX.size]):
        value = (0x8000 + addend) & 0xffff
        if kind == 128:
            struct.pack_into('<H', body, offset, value)
        else:
            body[offset] = value >> 8 if kind == 64 else value & 255
    # In the existing ABI 512 is the argv/envp window marker. The loader
    # zeroes all memory above DATA up to $9B00, including the actual BSS.
    return HEADER.pack(0o407, text, data, 512, 0, 0x8000, 0, 1) + body


if __name__ == '__main__':
    cli = argparse.ArgumentParser()
    cli.add_argument('-o', type=Path, required=True)
    cli.add_argument('--heap', type=int, required=True)
    cli.add_argument('--stack', type=int, required=True)
    cli.add_argument('--x80',type=Path)
    cli.add_argument('--brk32',type=Path)
    cli.add_argument('--mode', choices=['auto','runtime','foreground','scheduled'],
                     default='auto', help='entry contract (default: preserve all entries)')
    cli.add_argument('sources', nargs='+')
    args=cli.parse_args()
    args.o.write_bytes(cheapest(args.sources,args.heap,args.stack,
        args.x80.read_bytes() if args.x80 else None,
        args.brk32.read_bytes() if args.brk32 else None, args.mode))
