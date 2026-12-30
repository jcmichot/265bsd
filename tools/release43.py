"""Promote the exact hybrid WIP5, retaining inode numbers when guides grow."""
from pathlib import Path
from hashlib import sha256
from installbin import Volume
import sys

raw=bytearray(Path('TMPFS-WIP5-02740.po').read_bytes())
assert sha256(raw).hexdigest()=='0be201e58fba50445656735bed9012b3adc92b532b25f8d5b15984a1878c5bc0'
from aout import image
import subprocess

# Build the console program from the supplied source and wrap it as X80.
subprocess.run(["cl65", "-t", "none", "--cpu", "65c02", "-Os",
                "-D", "BSD65_SOURCE_TREE", "-I", "x80", "-C", "x80/x.cfg",
                "-o", "tmp5/getty.raw", "x80/start.s", "x80/getty.c", "x80/lib.c"], check=True)
getty = image(Path("tmp5/getty.raw").read_bytes(), 4)

# Rebuild the CS dispatcher without modifying the frozen input disks.
subprocess.run(["cl65", "-t", "none", "--cpu", "65c02", "-Os",
                "-D", "BSD65_SOURCE_TREE", "-I", "x80", "-C", "x80/x.cfg",
                "-o", "tmp5/router.raw", "x80/start.s", "x80/csroute.c", "x80/lib.c"], check=True)
router = image(Path("tmp5/router.raw").read_bytes(), 68)

# Use the same inode guard as the kernel. The X80 adapter is fixed,
# while the editor engine and vi overlays are built with LLVM-MOS.
def editor(unit, name, offset):
    import struct
    code = bytearray(Path(unit, name).read_bytes())
    pos = 16 + offset - 8
    address = int.from_bytes(code[pos+1:pos+3], 'little')
    code[pos:pos+10] = struct.pack('<BHBHBHB', 0xad, address, 0xae, address+1,
                                   0x20, 0x6890, 0xea)
    return bytes(code)

programs = {
    '/bin/vi': editor('vi2', 'vi', 0x9ea),
    '/bin/ue': editor('ue3', 'ue', 0x96c),
    '/bin/nano': editor('nano', 'nano', 0xa06),
}
programs['/bin/ee'] = programs['/bin/ue']
for name in ('viblock', 'viex', 'vire'):
    programs['/lib/' + name] = Path('vi2', name).read_bytes()

# The high-memory Applesoft layout requires both halves of the gate.
def build_x80(name, sources, flags, config, entry):
    target = Path("tmp5", name + ".raw")
    subprocess.run(["cl65", "-t", "none", "--cpu", "65c02", "-Os",
                    "-D", "BSD65_SOURCE_TREE", "-I", "x80", "-C", config,
                    "-o", target, *flags, "x80/start.s", *sources, "x80/lib.c"],
                   check=True)
    return image(target.read_bytes(), 4, entry=entry)

programs["/usr/local/bin/mystery"] = build_x80(
    "mystery", ["x80/applesoft.c", "x80/applegate.s"],
    ["-D", "HIGH_BASIC", "--asm-define", "HIGH_BASIC"], "x80/apple.cfg", 0x8000)
programs["/lib/pasxtype"] = build_x80(
    "pasxtype", ["ports/pascal/pasxtype.c"], ["-D", "PASCAL_X80"],
    "x80/x20.cfg", 0x7000)

programs["/bin/make"] = build_x80(
    "make", ["x80/make.c"], [], "x80/x.cfg", 0x8000)

# Keep the table paths in the native passes consistent with the V7 layout.
for unit in ("skip", "decl", "math"):
    wide = unit == "decl"
    flags = ["-D", "F77_X80"]
    if wide:
        flags.extend(["-D", "F77_FAR", "-D", "PASS_BUFFER=512", "-D", "F77_REUSE_BLOCK"])
    programs["/lib/f77" + unit] = build_x80(
        "f77" + unit, ["contrib/f77/src/" + unit + "pass.c"], flags,
        "x80/x20.cfg" if wide else "x80/x.cfg", 0x7000 if wide else 0x8000)

programs["/bin/cards"] = build_x80(
    "cards", ["x80/tools.c"], ["-D", "CMD_cards", "-D", "CARDS_BOOT", "-D", "RAW_ARGS"],
    "x80/x.cfg", 0x8000)
programs["/etc/rc"] = Path("rootfs/etc/rc").read_bytes()
# The original main called extended("/bin/cards", "") just before /etc/rc.
# Let rc own the inventory so the command runs exactly once.
start = 1034 * 512 + 55
call = bytes.fromhex("a93da2d3200e60a921a2d1203a1a")
assert raw[start:start+len(call)] == call
raw[start:start+len(call)] = bytes([0x80, len(call)-2]) + bytes([0xea]) * (len(call)-2)

import guest_banks
guest_banks.install(raw)
disk=Volume(raw)
seen=set()
def update(ino,path,parent=None):
    if ino in seen:
        return
    seen.add(ino)
    kind=disk.word(disk.node(ino)) & 0xf000
    if kind==0x4000:
        for name,child in disk.entries(ino).items():
            if name not in ('.','..'):
                update(child,path+'/'+name,ino)
        return
    if kind!=0x8000:
        return
    before=bytes(disk.bytes(ino))
    if path in programs:
        after = programs[path]
    elif path == '/usr/local/bin/hack':
        after = guest_banks.fix_hack(before)
    elif path == '/bin/ed':
        # Mirror editSave in the frozen X80 image without moving its strings.
        # The block exchange only handles root V7 inodes.
        original = b'/tmp/.vi-save\0'
        assert before.count(original) == 1
        after = before.replace(original, b'/.ed-save'.ljust(len(original), b'\0'))
    elif path == '/bin/ping':
        after = router
    elif path == '/bin/getty':
        after = getty
    elif path == '/etc/motd':
        after = Path('rootfs/etc/motd').read_bytes()
    elif path.startswith('/usr/local/265BSD/') and path.endswith('.TXT'):
        after=(Path('docs/ascii')/Path(path).name).read_bytes()
    elif path=='/unix' or path.startswith(('/bin/','/usr/man/')):
        after=before.replace(b'0.27.40',b'0.27.43')
    else:
        return
    if after==before:
        return
    blocks=list(disk.blocks(ino))
    if (len(after)+511)//512!=len(blocks):
        disk.file(parent,Path(path).name,after,disk.word(disk.node(ino)),sha256(before).hexdigest())
        assert disk.bytes(ino)==after
        return
    for i,block in enumerate(blocks):
        part=after[i*512:i*512+512]
        raw[block*512:block*512+len(part)]=part
    disk.put(disk.node(ino)+8,len(after)>>16)
    disk.put(disk.node(ino)+10,len(after)&65535)
    assert disk.bytes(ino)==after
# Move the original V7 entries without reallocating their inodes.
# The historical root directory fits in one sector.
root = disk.entries(2)
lib = root["lib"]
assert disk.size(2) <= 512
base = next(iter(disk.blocks(2))) * 512
names = ("f77.mk", "f77b.mk", "f77o.mk", "f77xf.mk", "f77bf.mk",
         "f77of.mk", "f77math.tbl", "f77.tbl")
for name in names:
    disk.add(lib, name, root[name])
    if name.endswith(".mk"):
        programs["/lib/" + name] = Path("contrib/f77/runtime", name).read_bytes()
    for pos in range(base, base + disk.size(2), 16):
        if disk.word(pos) == root[name]:
            raw[pos:pos+16] = bytes(16)
            break
# The boot sectors address the logo by block number. Relocate the
# directory entry only, keeping the inode, data and boot map unchanged.
logo = root["bootlogo.rle"]
logo_blocks = list(disk.blocks(logo))
disk.add(root["etc"], "bootlogo.rle", logo)
for pos in range(base, base + disk.size(2), 16):
    if disk.word(pos) == logo:
        raw[pos:pos+16] = bytes(16)
        break
assert "bootlogo.rle" not in disk.entries(2)
assert list(disk.blocks(logo)) == logo_blocks
assert not any(n.startswith("f77") for n in disk.entries(2))
update(2,'')

# Ship small, standalone examples. Keep negative compiler tests off the disk.
local = disk.entries(disk.entries(2)['usr'])['local']
examples = disk.directory(local, 'f77')
source = Path('contrib/f77')
for name in ('README', 'hello.f'):
    disk.file(examples, name, (source / 'examples' / name).read_bytes(), 0o100644)
for name in ('args', 'common77', 'cube', 'features', 'first', 'float', 'func',
             'logical77', 'matrix', 'six', 'trig77', 'power77', 'sqrt77'):
    filename = name + '.f'
    disk.file(examples, filename, (source / 'tests' / filename).read_bytes(), 0o100644)
# Install the additional command pages, then index the actual manual directory.
manual = 2
for component in ('usr', 'man', 'man1'):
    manual = disk.entries(manual)[component]
for topic in ('csdiag csget csindex csnfs csnfsmnt cssmb cssmbmnt csudp '
              'f77 ftpcli selnfs selsmb tmpboot tmptest').split():
    page = topic + '.1'
    disk.file(manual, page, Path('rootfs/usr/man/man1', page).read_bytes(), 0o100644)
pages = disk.entries(manual)
topics = sorted(name[:-2] for name in pages if name.endswith('.1'))
index = 'INDEX(1)    2.65BSD\n\nman command  |  Space: next page  |  q: quit\n\n'
for i in range(0, len(topics), 5):
    index += ''.join(name.ljust(15) for name in topics[i:i+5]).rstrip() + '\n'
disk.file(manual, 'index.1', index.encode('ascii'), 0o100644,
          sha256(disk.bytes(pages['index.1'])).hexdigest())
assert b'2.65BSD 0.27.43 APPLE2E' in raw[1026*512:1075*512]
assert len(raw)==65535*512
Path(sys.argv[1]).write_bytes(raw)
