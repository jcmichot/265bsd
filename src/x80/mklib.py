"""Small relocatable assembly routines. AX = low/high bytes, $28-$29 scratch."""
from pathlib import Path
from struct import pack
from subprocess import run
import runpy
runpy.run_path("x80/ctype161.py")
out=Path('out')
def module(code, symbols, reloc=b''):
    table=b''.join(pack('<Hc13s',offset,kind,name.encode()) for offset,kind,name in symbols)
    table+=b'N65!'+pack('<H',len(symbols))
    return pack('<8H',0o407,len(code),0,0,len(table),0,len(reloc),128)+code+reloc+table

# A single external reference to the assembly main function.
(out/'crt0.o').write_bytes(module(bytes.fromhex('20 00 00 4c 06 03'),
    [(0,b't','_start'),(0,b'U','_main')],pack('<HBBH',1,0,1,0)))
# Include the actual V7 objects built by the native compiler, plus independent
# 65C02 members for hardware calls, ctype, printf and arithmetic helpers.
archive=Path('pcc65/v7native.a').read_bytes()
assert archive[:2]==pack('<H',0o177545)
members=[]
off=2
while off<len(archive):
    name=archive[off:off+14].split(b'\0')[0].decode().removesuffix('.o')
    size=int.from_bytes(archive[off+24:off+26],'little')
    obj=archive[off+26:off+26+size]
    assert len(obj)==size and size>=16
    members.append((name,obj))
    off+=26+size+(size&1)
assert off==len(archive)
routines="""
fastinit fastalloc fastmark fastrelease
time alarm sleep envptr getenv setenv unsetenv putenv execve dup2 waitpid getpgrp setpgid killpg mkfifo index rindex swab ltol3 l3tol atol srand rand dup pipe kill isatty mkdir rmdir
malloc free calloc realloc brk sbrk xmalloc xmallocram xfree xread xwrite xram indcall setjmp longjmp mul16 sync puts puts80 utoa strtoul putchar exit getpid getppid fork wait read write close open
isalpha isupper islower isdigit isxdigit isspace ispunct isalnum isprint
iscntrl toupper tolower printf getchar creat unlink inv16 not16 eq16 ne16
bfread bfwrite ult16 ugt16 ule16 uge16 udiv16 umod16 ushr16
lt16 gt16 le16 ge16 shl16 shr16 div16 mod16 memcpy memset memcmp strchr strrchr strstr
"""
curses="initscr endwin clear erase refresh move addch addstr getch ttycols ttylines".split()
routines+=" ioctl "+" ".join(curses)
for name in routines.split()+["w"+str(i) for i in range(38)]:
    src=out/'routine.s'
    binary="WBINARY = 1\n" if name[0]=='w' and name[1:].isdigit() and (8<=int(name[1:])<=20 or name=="w23") else ""
    src.write_text(binary+'.setcpu "65C02"\nFN_'+name+' = 1\n.include "x80/libc65.inc"\n')
    run(['cl65','-t','none','--asm-include-dir','.','-C','app.cfg','-o','out/routine',str(src)],check=True)
    members.append((name,module((out/'routine').read_bytes(),[(0,b'T','_'+name)])))

def record(name,size):
    return pack('<14s4xBBHHH',name.encode(),0,0,0o644,0,size)

# One exported symbol per member. The native linker reads this directory
# before accessing the selected members and their dependencies.
def archive65(path, members):
    index=bytearray()
    lib=bytearray()
    for name,obj in members:
        index+=pack('<14sH',('_'+name).encode(),28+16*len(members)+len(lib))
        lib+=record(name+'.o',len(obj))+obj+bytes(len(obj)%2)
    path.write_bytes(pack('<H',0o177545)+record('__.SYMDEF',len(index))+index+lib)

# Public far handles share the process allocator. Relocatable tail
# jumps preserve the stack arguments and expose the underlying heap
# dependency to the automatic model selector.
far_api = dict(faralloc="xmalloc", farfree="xfree", farread="xread",
               farwrite="xwrite", farram="xram")
for name, target in far_api.items():
    members.append((name, module(bytes([0x4c, 0, 0]),
        [(0,b'T','_'+name),(0,b'U','_'+target)], pack('<HBBH',1,0,1,0))))

# Keep the most frequently imported routines in the first index block.
# Leave the relative order and bytes of all other members unchanged.
hot = "puts puts80 putchar printf strlen strcpy strcmp memcpy memset strcat atoi mul16 eq16 ne16 lt16 gt16 le16 ge16 div16 mod16 indcall malloc free open read write close exit".split()
ranks = {name: i for i, name in enumerate(hot)}
members.sort(key=lambda member: ranks.get(member[0],len(hot)))
members.extend(runpy.run_path("pcc65/accounts/archive.py")["accounts"]())
archive65(out/'libc.a',members)
archive65(out/'libcurses.a',[(n,o) for n,o in members if n in curses])
# The resident dispatcher supplies bank-aware versions of the ABI helpers.
bridge=[]
for i,name in enumerate(("indcall","setjmp","longjmp")):
    code=bytes([0x4c,0xa4+3*i,0x80])
    bridge.append((name,module(code,[(0,b'T','_'+name)])))
archive65(out/'bank.a',bridge)

# Reassemble only page-three clients. Map heap operations to the guest
# wrappers in pccstart.s instead of passing AUX addresses to BRK 70.
aux_members=[]
heap_calls=['malloc','calloc','realloc','free','brk','sbrk']
for name,obj in members:
    code=None
    # The AUX runtime has no BRK 70 transfer gate. Never issue BRK
    # with a pointer into an AUX application buffer.
    if name in far_api:
        continue
    if name in heap_calls:
        code=pack('<BH',0x4c,0x0808+3*heap_calls.index(name))
    elif name in ('puts','puts80'):
        code=pack('<BH',0x4c,0x081c)  # pccstart.s mailbox writer
    elif name in ('putchar','printf'):
        src.write_text('.setcpu "65C02"\nPCCOUT = $0805\nFN_'+name+' = 1\n.include "x80/libc65.inc"\n')
        run(['cl65','-t','none','--asm-include-dir','.','-C','app.cfg','-o','out/routine',str(src)],check=True)
        code=(out/'routine').read_bytes()
    if code is not None:
        obj=module(code,[(0,b'T','_'+name)])
    aux_members.append((name,obj))
archive65(out/'libc32.a',aux_members)
