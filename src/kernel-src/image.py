"""Volume V7 PDP-11 et modules de 2.65BSD. Toutes les adresses sont en blocs."""
import os
from pathlib import Path
from struct import pack_into

out = Path("out")
blocks = int(os.getenv("BLOCKS","65535"))
if not 8192 <= blocks <= 65535:
    raise SystemExit("BLOCKS entre 8192 et 65535")
disk=bytearray(blocks*512)
modules=['SH','PROBE','READLINE','MEMORY','FAULT','TTY','EXSYS','PROC','CLOCK']
end=blocks-256-21*len(modules)
def put(b,data):
    disk[b*512:b*512+len(data)]=data
assert (out/"EXSYS").stat().st_size<=3584
assert (out/"MEMORY").stat().st_size<=4608
for i,name in enumerate(modules):
    if name is None:continue  # ancien module réservé pour compatibilité disque
    file=out/name
    if file.exists():
        data=file.read_bytes()
        assert len(data)<=21*512
        put(end+i*21,data)
# Après copie du pilote en Language Card, les routines de démarrage
# à $9600 ne sont plus nécessaires et seront écrasées par le shell.
# Suite de PROC dans deux blocs réservés après les 8 Kio du scheduler.
# Unused tail of the TTY slot. Keep 5 blocks for the exec overlay.
assert (out/"TTY").stat().st_size <= 16*512
put(end+5*21+16,(out/"RELOC").read_bytes())
put(end+6*21+12,(out/"LEASE").read_bytes())
put(end+6*21+7,(out/"POSIX").read_bytes())
put(end+7*21+16,(out/'PROCEX').read_bytes())
put(end+7*21+18,(out/"GUARD").read_bytes())
assert (out/"GUARD").stat().st_size<=1024
assert (out/"FAULT").stat().st_size<=10*512
put(end+7*21+20,(out/"X20").read_bytes())
put(end+4*21+10,(out/"fix").read_bytes())
put(end+8*21+8,(out/'INIT').read_bytes())
assert (out/'INIT').stat().st_size<=4096
put(end+8*21+16,(out/'DIAG').read_bytes())
# Last two CLOCK sectors are already read during boot.
heap=(out/'HEAP').read_bytes()
assert len(heap)<=722
put(end+8*21+19,heap)
# La seconde partie du shell occupe les onze derniers blocs du module NET.
assert (out/"PROBE").stat().st_size<=2048
put(end+21+5,(out/"CONSOLE").read_bytes())
assert (out/"READLINE").stat().st_size<=10*512
put(end+2*21+10,(out/"SHX").read_bytes())
# Garder la géométrie des volumes 0.6.2.

boot=(out/'boot').read_bytes()
kernel=(out/'kernel').read_bytes()
assert len(boot)<=512 and len(kernel)<=50*512
put(0,boot)
assert len(kernel)<=45*512
put(1026,kernel)
# Startup must return below $8600 when overlay 9 replaces its upper half.
early=next(line for line in (out/"kernel.map").read_text().splitlines() if line.startswith("EARLY "))
assert int(early.split()[2],16)<0x8600, "EARLY overlaps the probe overlay"
put(1071,(out/'EARLY').read_bytes())
def inode(ino,mode,length,addresses,links=1):
    p=1024+(ino-1)*64
    pack_into('<6H',disk,p,mode,links,0,0,0,length)
    for i,b in enumerate(addresses):
        pack_into('<BH',disk,p+12+i*3,0,b)
def directory(ino,b,parent,entries):
    items=[('.',ino),('..',parent)]+entries
    for i,(name,index) in enumerate(items):
        pack_into('<H14s',disk,b*512+16*i,index,name.encode())
    inode(ino,0o40755,16*len(items),[b],7 if ino==2 else 2)

# Inode 1 réservé, 3 pour le noyau. 51 blocs jusqu'à l'indirection.
inode(1,0o100000,0,[])
inode(3,0o100444,51*512,list(range(1026,1036))+[1077])
for i in range(41):
    pack_into('<HH',disk,1077*512+i*4,0,1036+i)
apps=['hello','writer','upper','spawn','fork']
entries=[]
for i,name in enumerate(['motd']+apps):
    data=(out/name).read_bytes() if i else Path("rootfs/etc/motd").read_bytes()
    assert len(data)<=512
    put(1079+i,data)
    inode(4+i,0o100555 if i else 0o100444,len(data),[1079+i],1)
    if i: entries.append((name,4+i))
for i,name in enumerate(['bin','etc','tmp','usr','home']):
    directory(10+i,1085+i,2,[('motd',4)] if name=='etc' else [])
    entries.append((name,10+i))
test_app=(out/"proctest").read_bytes()
assert 0<len(test_app)<=512
put(1090,test_app)
inode(15,0o100555,len(test_app),[1090])
entries.append(("proctest",15))
for k,app in enumerate(["produce","consume","sigwatch"]):
    data=(out/app).read_bytes()
    assert 0<len(data)<=512
    put(1091+k,data)
    inode(16+k,0o100555,len(data),[1091+k])
    entries.append((app,16+k))
from aout import DEMOS, image
tools=[item for item in entries if item[0] in DEMOS]
directory(2,1078,2,[item for item in entries if item not in tools]+[('unix',3)])
# Two mount-path blocks, 16 private FS indexes, two video snapshots and xmalloc.
end-=14+276+2+16*336+192+2048  # BRK32 snapshots, video, X blocks and mount tables
pack_into('<HHH',disk,512,1026,0,end)
def chain(pos,values):
    pack_into('<H',disk,pos,len(values))
    for k,b in enumerate(values):
        pack_into('<HH',disk,pos+2+4*k,0,b)
stack=[0]
for b in range(end-1,1093,-1):
    if len(stack)==50:
        chain(b*512,stack)
        stack=[]
    stack.append(b)
chain(518,stack)
put_marker=512+480
disk[put_marker:put_marker+4]=b'B06!'
pack_into('<HHH',disk,512+418,0,end-1094,8192-18)
# Image liée de Bourne, avec les deux segments à leur adresse d'exécution.
shell=(out/'SH').read_bytes().ljust(10752,b'\0')+(out/'SHX').read_bytes()
(out/'bin/sh').write_bytes(image(shell.ljust(16384,b'\0'),16))
from installbin import install, Volume
volume=Volume(disk)
from installbin import system_dirs
ram=volume.directory(2,"ram")
assert ram==19
disk[volume.node(12)+51]=1
disk[volume.node(ram)+51]=2
system_dirs(volume)
volume.put(volume.node(volume.directory(2,"root")),0o40700)
volume.put(volume.node(12),0o41777)
home=volume.node(volume.directory(14,"demo"))
pack_into("<HH",disk,home+4,100,20)
volume.put(home,0o40750)
volume.file(11,"fstab",b"/dev/hd1 / v7 rw 1 1\nramfs /ram ramfs rw 0 0\ntmpfs /tmp tmpfs rw,size=auto 0 0\n",0o100644)
for account_file in ("passwd","group"):
    volume.file(11,account_file,Path("rootfs/etc",account_file).read_bytes(),0o100644)
volume.file(11,"rc",Path("rootfs/etc/rc").read_bytes(),0o100644)
volume.file(11,"rc.conf",Path("rootfs/etc/rc.conf").read_bytes(),0o100644)
volume.file(11,"hostname",Path("rootfs/etc/hostname").read_bytes(),0o100644)
volume.file(11,"resolv.conf",Path("rootfs/etc/resolv.conf").read_bytes(),0o100644)
srcdir=volume.directory(13,"src")
volume.file(srcdir,"sync.c",Path("pcc65/sync.c").read_bytes(),0o100644)
pccdir=volume.directory(srcdir,"pcc")
for unit in ("front.gl","back.gl","front.c","target.h","native.h","pages.h","large.h","back.c","tree.h","grammar.h","test.c","multi.c","io.c","control.c","libtest.c","record.c","heap.c","types.c","bits.c","wide.c","real.c","macro.c","precision.c","alias.c","calls.c","overlay.c","local.c","flow.c","indirect.c","globals.c","matrix.c","init.c","initmain.c"):
    volume.file(pccdir,unit,Path("pcc65",unit).read_bytes(),0o100644)
volume.file(pccdir,"Makefile",Path("pcc65/Makefile.native").read_bytes(),0o100644)
# Reproduce the local include paths of the two PCC passes on V7.
for local in ("x80/pcc.c","x80/cc.c","x80/pcc1.c","x80/pcc16.c","x80/pccg16.c","x80/pccpack.c","x80/pcc2.c","x80/pccx.c","x80/pccw.c","x80/macros162.h","x80/lib.h","x80/abi.h","sys.h","monitor.h","msg.h","clock.h","aout.h","bash/frame.h"):
    f=Path(local)
    parent=srcdir if f.parent==Path(".") else volume.directory(srcdir,str(f.parent))
    volume.file(parent,f.name,f.read_bytes(),0o100444)
usrbin=volume.directory(13,'bin')
for name,index in tools:
    volume.add(usrbin,name,index)
# System tools retain /bin. Optional applications are installed once.
local=volume.directory(volume.directory(13,"local"),"bin")
from basicdemo import encode
demos=volume.directory(volume.directory(13,"local"),"applesoft")
for demo in sorted(Path("rootfs/usr/local/applesoft").glob("*.BAS")):
    volume.file(demos,demo.name,encode(demo),0o100644)
from mystery import install_game
install_game(volume, demos)
localNames="br32 br32ov mystery hack arithmetic backgammon chess fish fortune hangman lantern quiz mbtest mpcheck b2e".split()
install(disk, (("c4" if f.name=="cc" else f.name,f.read_bytes()) for f in sorted((out/'bin').iterdir()) if f.name not in localNames))
for app in localNames:
    volume.file(local,app,(out/"bin"/app).read_bytes(),0o100555 if app in ("br32","br32ov","mpcheck","b2e","hack") else 0o101555)
basic=volume.entries(10)["applesoft"]
volume.add(10,"basic",basic)
volume.put(volume.node(basic)+2,2)
bash=volume.entries(10)["bash"]
volume.add(10,"bash-1.14.7",bash)
volume.put(volume.node(bash)+2,2)
helpdir=volume.directory(volume.directory(13,"lib"),"b205")
for page in sorted((out/"gnu"/"help").iterdir()):
    name="group_braces" if page.name=="grouping_braces" else page.name
    volume.file(helpdir,name,page.read_bytes(),0o100444)
pcc=volume.entries(10)["pcc"]
volume.add(10,"cc",pcc)
volume.put(volume.node(pcc)+2,2)
games=volume.directory(13,"games")
hackdir=volume.directory(games,"hack")
for item in sorted((out/"hack-data").iterdir()):
    volume.file(hackdir,item.name,item.read_bytes(),0o100444)
for folder in ("lib","quiz.k"):
    parent=volume.directory(games,folder)
    for item in sorted(Path("rootfs/usr/games",folder).iterdir()):
        volume.file(parent,item.name,item.read_bytes(),0o100444)
from installbin import system_files
from repro_ar65 import canonical_archive
def files(folder):
    paths=[Path("pcc65/pcc.tbl"),Path("pcc65/pccflow"),Path("pcc65/pccinit"),out/"bankcore",out/"bankparse",out/"bank.a",out/"shparse",out/"b2lex",out/"bash205",out/"pcopy",out/"crt0.o",out/"crtx80.o",out/"libcx.a",out/"pccsuper",out/"pccovsuper",out/"winbrk",out/"winx80",out/"pccboot",out/"pccheap",out/"libc32.a",out/"libc.a",out/"libcurses.a",out/"c4rt",out/"libx80.a",out/"c65",out/"crt65",out/"prodos",out/"sedrun",out/"aplbridge",out/"apltext",out/"aplvideo",out/"aplsave",out/"aplindex",out/"aplv7",out/"apldir",out/"apldos",out/"doswrite",out/"bre",out/"ere"] if folder=="lib" else sorted(Path("rootfs/usr/include").iterdir())
    entries = []
    for path in paths:
        if path.is_file():
            payload = path.read_bytes()
            if path.name == "libx80.a":
                payload = canonical_archive(payload)
            entries.append((path.name, payload))
    return entries
system_files(disk,files)
# Historical sources and active headers live in distinct trees.
def headers(parent, directory):
    for f in sorted(directory.iterdir()):
        if f.is_dir():
            headers(volume.directory(parent,f.name),f)
        elif f.suffix==".h":
            volume.file(parent,f.name,f.read_bytes(),0o100444)
headers(volume.directory(volume.directory(srcdir,"v7"),"include"), Path("pcc65/usr/include"))
headers_dir=volume.directory(volume.directory(srcdir,"v7"),"libc")
for unit in sorted(Path("pcc65/usr/src/libc/gen").glob("*.c")):
    volume.file(headers_dir,unit.name,unit.read_bytes(),0o100444)
headers(volume.directory(volume.directory(13,"include"),"sys"),Path("rootfs/usr/include/sys"))
langdir=volume.directory(srcdir,"lang")
for unit in sorted(Path("rootfs/usr/src/lang").iterdir()):
    volume.file(langdir,unit.name,unit.read_bytes(),0o100644)
from installbin import manuals
manuals(disk,[(p.name,p.read_bytes()) for p in sorted(Path("rootfs/usr/man/man1").glob("*.1"))])
# Install plain ASCII documentation after allocating the fixed system inodes.
docs = volume.directory(volume.directory(13, "local"), "265BSD")
for name in ("APPLESOFT.TXT", "EMULATORS.TXT", "README.TXT", "TECH.TXT", "UPDATE.TXT"):
    text = (Path("rootfs/usr/local/265BSD") / name).read_bytes()
    text.decode("ascii")
    # The owner may edit the installed documentation with vi.
    volume.file(docs, name, text, 0o100644)
from ports.ansi.install import install as install_ansi
from ports.pascal.install import install as install_pascal
for tool in ('ccmode','ldwin','c2','c2b'):
    volume.file(volume.entries(2)['lib'], tool, image((out/tool).read_bytes(),4), 0o101555)
install_ansi(volume)
install_pascal(volume)
from ports.f77.install import install as install_f77
install_f77(volume)
passwd_node=volume.node(volume.entries(10)["passwd"])
volume.put(passwd_node,volume.word(passwd_node)|0o4000)
# Raw disk maintenance requires the console administrator.
for command in ("newfs","fsck","reboot","halt","mount","umount","doswrite"):
    ino=volume.entries(10).get(command)
    if ino:
        addr=volume.node(ino)
        volume.put(addr,volume.word(addr) & ~0o077)
(out/os.getenv('DISK_NAME','bsd65.po')).write_bytes(disk)
print('kernel',len(kernel),'boot',len(boot),'image',len(disk))
