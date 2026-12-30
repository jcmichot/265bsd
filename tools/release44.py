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
                "-D", "LONG_ARGS", "-o", "tmp5/getty.raw", "x80/start.s", "x80/getty.c", "x80/lib.c"], check=True)
getty = image(Path("tmp5/getty.raw").read_bytes(), 4)

# Rebuild the CS dispatcher without modifying the frozen input disks.
subprocess.run(["cl65", "-t", "none", "--cpu", "65c02", "-Os",
                "-D", "BSD65_SOURCE_TREE", "-I", "x80", "-C", "x80/x.cfg",
                "-D", "LONG_ARGS", "-o", "tmp5/router.raw", "x80/start.s", "x80/csroute.c", "x80/lib.c"], check=True)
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

programs["/bin/applesoft"] = build_x80(
    "basic", ["x80/applesoft.c", "x80/applegate.s"], [], "x80/apple.cfg", 0x8000)
programs["/bin/basic"] = programs["/bin/applesoft"]
# Any classic command using the common argv adapter may opt into AV1.
# Preserve the reserved JMP padding as an ABI capability record.
def argv_image(data):
    data = bytearray(data)
    assert data[16] == 0x4c and data[19:22] == bytes(3)
    data[19:22] = b'AV1'
    return bytes(data)

def build_brk(name, source, flat=False):
    dest = Path('tmp5', name + '.raw')
    layout = Path('tmp5', name + '.brk.map')
    subprocess.run(["cl65", "-t", "none", "--cpu", "65c02", "-Os",
                    "-D", "LONG_ARGS", "-D", "CMD_" + name,
                    *(["-D", "FLAT_ARGS"] if flat else []), "-C", "bin-src/user.cfg",
                    "-m", layout, "-o", dest, "bin-src/start.s",
                    "bin-src/dircall.s", "bin-src/" + source], check=True)
    return argv_image(image(dest.read_bytes(), 1, layout))

wrapper = bytearray(build_x80("bench", ["x80/bench.c"], ["-D", "FORWARD_ARGS"], "x80/x.cfg", 0x8000))
for cmd in ("time", "nice", "renice", "benchmark"):
    wrapper[19:22] = b"AVW" if cmd in ("time","nice") else bytes(3)
    programs["/bin/" + cmd] = bytes(wrapper)

for name in ("cat", "echo", "sum", "wc", "cal", "basename"):
    programs["/bin/" + name] = build_brk(name, "v7-" + name + ".c")
for source, names in {
    "v7-compare": "cmp comm", "v7-findline": "look", "more": "more", "paths": "rm mkdir rmdir",
    "v7-split": "split", "v7-checkeq": "checkeq", "v7-uniq": "uniq",
}.items():
    for name in names.split():
        programs["/bin/" + name] = build_brk(name, source + ".c")
programs["/bin/less"] = programs["/bin/more"]

for source, names in {
    "commands": "touch printf expr dirname tee",
    "lines": "head", "arithmetic": "let",
    "v7-small": "factor primes random tty yes true false",
    "identity": "uname hostname",
    "system": "clear mem ticks sleep pwd size cp",
}.items():
    for name in names.split():
        programs["/bin/" + name] = build_brk(name, source + ".c", flat=True)

for name, flags in (("ps", ["-D", "PROCESS_VIEW"]), ("sysctl", ["-D", "SYSCTL_VIEW"]),
                    ("systat", ["x80/row.s", "x80/wait.s"])):
    programs["/bin/" + name] = argv_image(build_x80(
        name, ["x80/monitor.c"], ["-D", "LONG_ARGS"] + flags, "x80/x.cfg", 0x8000))
for name in "jobs vmstat iostat top free".split():
    programs["/bin/" + name] = programs["/bin/systat"]

# The interactive dashboard has its own layout. Keep the shared command
# image for free, jobs, top, vmstat and iostat within the 16 KiB limit.
programs["/bin/systat"] = argv_image(build_x80(
    "systat-ui", ["x80/monitor.c"],
    ["-D", "LONG_ARGS", "-D", "SYSTAT_UI", "x80/row.s", "x80/wait.s"],
    "x80/x.cfg", 0x8000))

for name in ("ls", "file", "du", "cksum", "strings", "sha1", "sha256", "nm", "od", "hd",
             "ar", "console", "date", "dd", "dmesg", "env", "find", "kill",
             "killall", "man", "mkfifo", "newfs", "printenv", "ranlib",
             "strip", "tar", "test", "uptime", "video", "lex", "yacc", "bld", "osplit"):
    programs["/bin/" + name] = argv_image(build_x80(
        name, [("tmp3/" if name in ("ls", "find") else "x80/") + name + ".c"] + (["x80/time95.c", "x80/wait.s"] if name in ("date", "dmesg") else []), ["-D", "LONG_ARGS"] + (["-D", "ARG_INODES"] if name == "ls" else []),
        "x80/x20.cfg", 0x7000))

for name in ("id", "chmod", "chown", "chgrp"):
    programs["/bin/" + name] = argv_image(build_x80(
        name, ["tmp3/chmod.c"], ["-D", "LONG_ARGS", "-D", "CMD_" + name],
        "x80/x.cfg", 0x8000))

programs["/usr/local/bin/mystery"] = build_x80(
    "mystery", ["x80/applesoft.c", "x80/applegate.s"],
    ["-D", "HIGH_BASIC", "--asm-define", "HIGH_BASIC"], "x80/apple.cfg", 0x8000)
programs["/lib/pasxtype"] = build_x80(
    "pasxtype", ["ports/pascal/pasxtype.c"], ["-D", "PASCAL_X80"],
    "x80/x20.cfg", 0x7000)

programs["/bin/make"] = argv_image(build_x80(
    "make", ["x80/make.c"], ["-D", "LONG_ARGS"], "x80/x.cfg", 0x8000))

# Keep the table paths in the native passes consistent with the V7 layout.
for unit in ("skip", "decl", "math"):
    wide = unit == "decl"
    flags = ["-D", "F77_X80"]
    if wide:
        flags.extend(["-D", "F77_FAR", "-D", "PASS_BUFFER=512", "-D", "F77_REUSE_BLOCK"])
    programs["/lib/f77" + unit] = build_x80(
        "f77" + unit, ["contrib/f77/src/" + unit + "pass.c"], flags,
        "x80/x20.cfg" if wide else "x80/x.cfg", 0x7000 if wide else 0x8000)

# Flat command parsers keep their original scratch windows. Never let the
# expanded line overlap block buffers, the disk checker or the DOS bridge.
for name in ("ln mv write append save cache swap help disk diskerr diskcheck "
             "mkfile df umount cards fsck").split():
    folder = "tmp5" if name in ("df", "umount") else "x80"
    ceiling = {"diskcheck": 0xb000, "df": 0xb000, "mkfile": 0xb000,
               "mv": 0xbe00, "fsck": 0x9800}.get(name, 0xc000)
    wide = name == "fsck"
    flags = ["-D", "LONG_ARGS", "-D", "FLAT_ARGS", "-D", "CMD_" + name,
             "-D", "ARG_END=" + hex(ceiling)]
    if name in ("df", "umount"):
        flags.extend(["-D", "VFS_REMOTE"])
    if name == "cards":
        flags.extend(["-D", "CARDS_BOOT"])
    programs["/bin/" + name] = argv_image(build_x80(
        name, [folder + "/tools.c"], flags, "x80/x20.cfg" if wide else "x80/x.cfg",
        0x7000 if wide else 0x8000))

# Keep the frozen tmpfs stage intact. Enable network routing only in
# the final command set, including the RAM-backed /tmp protections.
programs["/bin/mount"] = build_x80(
    "mount-vfs", ["tmp5/tools.c"],
    ["-D", "RAW_ARGS", "-D", "CMD_mount", "-D", "VFS_REMOTE"],
    "x80/x.cfg", 0x8000)

# The W5100 helpers use the preserved kernel symbols and NETLIB ABI.
import shutil
Path("net3/out").mkdir(exist_ok=True)
shutil.copyfile("tests/release39/labels", "net3/out/labels")
for helper in ("nfsmount", "smbmount"):
    target = Path("net3/out") / helper
    flags = ["-DMOUNT_DIAGNOSTICS"]
    if helper == "smbmount":
        flags.append("-DSMB")
    subprocess.run([sys.executable, "nfs3/build.py", "net3/scan.c", target, *flags],
                   check=True)
    programs["/bin/" + helper] = target.read_bytes()

for name in ("sync", "reboot"):
    flags = ["-D", "LONG_ARGS"]
    if name == "reboot":
        flags += ["-D", "REBOOT", "x80/reset.s"]
    programs["/bin/" + name] = argv_image(build_x80(
        name, ["x80/power.c"], flags, "x80/x.cfg", 0x8000))

for name in ("login", "su", "passwd"):
    programs["/bin/" + name] = argv_image(build_x80(
        name, ["x80/login.c", "x80/sha2block.s"],
        ["-D", "LONG_ARGS", "-D", "CMD_" + name], "x80/x20.cfg", 0x7000))
for name in ("benchmark", "renice"):
    programs["/bin/" + name] = argv_image(build_x80(
        name, ["x80/bench.c"], ["-D", "LONG_ARGS"], "x80/x.cfg", 0x8000))
programs["/bin/tmptest"] = argv_image(build_x80(
    "tmptest", ["tmp3/tmptest.c"], ["-D", "LONG_ARGS", "-D", "ARG_END=0x9800"],
    "x80/x.cfg", 0x8000))
programs["/etc/rc"] = Path("rootfs/etc/rc").read_bytes()
# The original main called extended("/bin/cards", "") just before /etc/rc.
# Let rc own the inventory so the command runs exactly once.
start = 1034 * 512 + 55
call = bytes.fromhex("a93da2d3200e60a921a2d1203a1a")
assert raw[start:start+len(call)] == call
raw[start:start+len(call)] = bytes([0x80, len(call)-2]) + bytes([0xea]) * (len(call)-2)

# The resident kernel and the executable copy of SHX must agree.
subprocess.run(["cl65", "-t", "none", "-o", "tmp5/shell-fast", "tools/shell-fast.s"], check=True)
fast = Path("tmp5/shell-fast").read_bytes()
assert len(fast) <= 12 + 220 + 76
raw[start+2:start+14] = fast[:12]
callsite = 1034*512 + 0xcf
assert raw[callsite:callsite+3] == bytes.fromhex("203699")
raw[callsite:callsite+3] = bytes.fromhex("4c3920")

def patch_shell(data, base, tail=None):
    entry = base + 0x269
    tail = tail or base - 220
    assert data[entry:entry+3] == bytes.fromhex("200e60")
    assert data[tail:tail+220] == bytes(220)
    data[entry:entry+3] = bytes.fromhex("4c24a9")
    code, wrapper = fast[12:-76], fast[-76:]
    assert data[base+0xe0f:base+0xe12] == bytes.fromhex("20a2bd")
    assert data[base+0x15b4:base+0x1600] == bytes(76)
    data[base+0xe0f:base+0xe12] = bytes.fromhex("20b4bf")
    data[base+0x15b4:base+0x1600] = wrapper
    pipe = tail - 0x2924 + 0x1a2e
    assert data[pipe:pipe+3] == bytes.fromhex("2080a3")
    data[pipe:pipe+3] = bytes.fromhex("20bfbf")
    data[tail:tail+len(code)] = code

patch_shell(raw, 65142*512, 65090*512+0x2924)
# A default SIGALRM can finish the last runnable task. Count that as
# scheduler progress, just like a deferred sleep, before scanning again.
alarm_exit = 65237 * 512 + 0x317
assert raw[alarm_exit:alarm_exit+3] == bytes.fromhex("4c5ba6")
assert raw[65237*512+0x2a7:65237*512+0x2aa] == bytes.fromhex("2048ba")
raw[alarm_exit:alarm_exit+3] = bytes.fromhex("4ca7a2")

import guest_banks
guest_banks.install(raw)
# The POSIX overlay is fetched for every directory syscall. Amortize
# that transfer and the path lookup over a full 128-byte BRK buffer.
subprocess.run(["cl65", "-t", "none", "-o", "tmp5/dirbatch", "tools/dirbatch.s"], check=True)
def posix_patch(offset, expected, replacement):
    p = 65223 * 512 + offset
    assert raw[p:p+len(expected)] == expected
    assert len(expected) == len(replacement)
    raw[p:p+len(expected)] = replacement

batch = Path("tmp5/dirbatch").read_bytes()
posix_patch(0x9d0, bytes(len(batch)), batch)
posix_patch(0x17b, bytes.fromhex("4ca2b3"), bytes.fromhex("4cd0b7"))
posix_patch(0x27c, bytes.fromhex("a98420"), bytes.fromhex("4cdab7"))
posix_patch(0x294, bytes.fromhex("20c16520c35a"), bytes.fromhex("4c7923eaeaea"))
# The hardware callbacks and the BRK copy in PROC share a single write path.
subprocess.run(["cl65", "-t", "none", "-o", "tmp5/redirect", "tools/redirect.s"], check=True)
redirect = Path("tmp5/redirect").read_bytes()
assert len(redirect) == 167
proc = 65237 * 512
kernel = 1026 * 512 - 0x1000
assert raw[proc+0xd48:proc+0xd4e] == bytes.fromhex("a900a0039180")
assert raw[kernel+0x1100:kernel+0x1105] == bytes.fromhex("208d23f065")
assert not any(raw[proc+0x1fea:proc+0x2000])
raw[kernel+0x1100:kernel+0x116a] = redirect[:106]
raw[proc+0xd48:proc+0xd6f] = redirect[106:145]
raw[proc+0x1fea:proc+0x2000] = redirect[145:]
# Preserve the exact filesystem callbacks of the resident PROC image.
start_open = proc + 0x14f2
original = raw[start_open:start_open+115]
assert sha256(original).hexdigest() == "fc4ad7877c665443db65c2617f538ee846fce884b1c7a28d2a1684505a4ad592"
Path("tmp5/open.orig").write_bytes(original)
subprocess.run(["cl65", "-t", "none", "-o", "tmp5/diropen", "tools/diropen.s"], check=True)
opened = Path("tmp5/diropen").read_bytes()
assert len(opened) == len(original)
raw[start_open:start_open+115] = opened
# The network block stores the resident address, gateway and netmask.
network = kernel + 0x654c
assert raw[network:network+12] == bytes.fromhex("c0a80141c0a80101ffffff00")
raw[network:network+12] = bytes(12)
# The compact inode entry keeps its original address and calling convention.
site = kernel + 0x2dbd
assert sha256(raw[site:site+97]).hexdigest() == "96a7c25d3f9d3f0c8df7fe4101a0369b3c4d7732e24ffd349ad993f921682b7a"
subprocess.run(["cl65","-t","none","-o","tmp5/inodetime","tools/inodetime.s"],check=True)
body = Path("tmp5/inodetime").read_bytes()
assert len(body)==97
raw[site:site+97] = body
disk=Volume(raw)
bin_dir = disk.entries(2)["bin"]
lease_client = bytes(disk.bytes(disk.entries(bin_dir)["dhcp"]))
netconf = build_x80("netconf", ["x80/netconf.c"], [], "x80/x.cfg", 0x8000)
for command in ("dhcp", "ifconfig", "netstat"):
    programs["/bin/" + command] = netconf
for topic in ("dhcp", "ifconfig", "dns", "nslookup", "netstat", "ping"):
    page = "/usr/man/man1/" + topic + ".1"
    programs[page] = Path("rootfs" + page).read_bytes()
programs["/usr/man/man1/rsync.1"]=Path("rootfs/usr/man/man1/rsync.1").read_bytes()
programs["/etc/rc.conf"] = Path("rootfs/etc/rc.conf").read_bytes()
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
    if path == "/bin/sh":
        after = bytearray(before)
        patch_shell(after, 16 + 0x2a00)
    elif path in programs:
        after = programs[path].replace(b"0.27.39", b"0.27.47").replace(b"0.27.40", b"0.27.47")
    elif path == '/usr/local/bin/hack':
        after = guest_banks.fix_hack(before)
    elif path == '/bin/ed':
        # Mirror editSave in the frozen X80 image without moving its strings.
        # The block exchange only handles root V7 inodes.
        original = b'/tmp/.vi-save\0'
        assert before.count(original) == 1
        after = before.replace(original, b'/.ed-save'.ljust(len(original), b'\0'))
    elif path == '/bin/getty':
        after = argv_image(getty)
    elif path == '/etc/motd':
        after = Path('rootfs/etc/motd').read_bytes()
    elif path.startswith('/usr/local/265BSD/') and path.endswith('.TXT'):
        after=(Path('docs/ascii')/Path(path).name).read_bytes()
    elif path=='/unix' or path.startswith(('/bin/','/usr/man/')):
        after=before.replace(b'0.27.40',b'0.27.47')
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
import netclients
netclients.build(programs)
for module in ("csweb","csftp","csrsync","ftcp","rtcp"):
    disk.file(lib,module,programs.pop("/lib/"+module),0o101555 if module.startswith("cs") else 0o100444)
disk.file(lib,"wrsync",programs.pop("/lib/wrsync"),0o101555)
programs["/bin/rsync"]=argv_image(build_x80("rsdispatch",["x80/rsdispatch.c"],["-D","RAW_ARGS"],"x80/x.cfg",0x8000))
# Keep the loader's 68-flag software dispatcher separate from generic ping.
dispatch = kernel + 0x7364
assert raw[dispatch:dispatch+10]==b"/bin/ping\0"
raw[dispatch:dispatch+10]=b"/lib/csrt\0"
disk.file(lib,"csrt",argv_image(router),0o101555)
for command,data in (("arp",programs["/bin/ping"]),("traceroute",programs["/bin/ping"]),("route",netconf)):
    disk.file(bin_dir,command,data,0o101555)
programs["/bin/ping"]=programs.pop("/bin/pingloop")
import lease
lease.install(raw)
for editor_name in ("vi","vi0"):
    path="/bin/"+editor_name
    programs[path]=lease.space(programs.get(path,bytes(disk.bytes(disk.entries(bin_dir)[editor_name]))),editor_name=="vi0")
disk.file(lib, "d", programs.pop("/lib/d"), 0o101555)
disk.file(lib,"sessions",programs.pop("/lib/sessions"),0o101555)
disk.file(lib, "csinet", programs.pop("/lib/csinet"), 0o101555)
update(2,'')
disk.file(lib, 'dhcp', lease_client, 0o101555)
disk.file(disk.entries(2)['bin'], 'c89', argv_image(build_x80('c89', ['x80/c89.c'], ["-D", "LONG_ARGS"], 'x80/x.cfg', 0x8000)), 0o101555)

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
for topic in ('arp route traceroute c89 csdiag csget csindex csnfs csnfsmnt cssmb cssmbmnt csudp '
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
assert b'2.65BSD 0.27.47 APPLE2E' in raw[1026*512:1075*512]
assert len(raw)==65535*512
Path(sys.argv[1]).write_bytes(raw)
