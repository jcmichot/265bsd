"""Generate typed veneers from the kernel ABI and compile each independent pass."""
import os
from pathlib import Path
import re,sys,subprocess,shutil,concurrent.futures,ast,struct
sys.path.insert(0,'tools')
from aout import image
from installbin import Volume
base=Path('suites')
work=base/'work'
if work.exists() and not sys.argv[1:]:shutil.rmtree(work)
work.mkdir(exist_ok=True)
for name in ['x80','pcc65','bash','ports']:
    shutil.copytree(name,work/name,dirs_exist_ok=True)
for name in ['aout.h','sys.h','monitor.h','msg.h','clock.h']:
    shutil.copy('kernel-src/'+name,work)
for name in ['x80','pcc65']:
    shutil.copytree(work/'ports/ansi'/name,work/'ansi'/name,dirs_exist_ok=True)
for name in ['lib.h','abi.h','fastalloc.h','faralloc.h']:
    shutil.copy(work/'x80'/name,work/'ansi/x80')
for name in ['sys.h','monitor.h','msg.h','clock.h','aout.h','bash/frame.h']:
    (work/'ansi'/name).parent.mkdir(exist_ok=True)
    shutil.copy(work/name,work/'ansi'/name)
# Replace only function calls, keeping native Xapi field accesses.
declarations='char *ultoa(unsigned long,char*,int);\nchar *itoa(int,char*,int);\n#define utoa ultoa\n'
bridge=(base/'bridge.c').read_text()
calls={}
for table,header in [('os','x80/abi.h'),('vol','sys.h')]:
    source=(work/header).read_text()
    for ret,name,sig in re.findall(r'\b(u8|u16|u32|void) \((?:__fastcall__ )?\*(\w+)\)\(([^)]*)\);',source):
        if name not in 'find create unlink size mode read write truncate aux busy chmodx decimal getinode yieldCPU getkey link print put refresh save block'.split():continue
        types=[] if sig=='void' else sig.split(',')
        proto=ret+' gate_'+name+'('+','.join(t+' a'+str(i) for i,t in enumerate(types))+')'
        declarations+=proto+';\n'
        calls[table+'->'+name+'(']='gate_'+name+'('
        bridge+='\n'+proto+'{\n    targetAPI=(unsigned)'+table+'->'+name+';\n'
        offset=0
        for i in reversed(range(len(types)-1)):
            bridge+=f'    memcpy(params+{offset},&a{i},sizeof(a{i}));\n'
            offset+={'u8':1,'u32':4}.get(types[i],2)
        last='a'+str(len(types)-1) if types else '0'
        bridge+=f'    lastArg=(unsigned){last}; countBytes={offset}; invoke();\n'
        if ret!='void':bridge+='    return ('+ret+')answer;\n'
        bridge+='}\n'
(work/'bridge.c').write_text(bridge)
for folder in ['x80','ansi/x80']:
    with (work/folder/'lib.h').open('a') as f:f.write('\n'+declarations)
from compact import adapt
adapt(work)
from compact import pages,groups
pages(work)
from linkpages import split_linkers
split_linkers(work)
linkers=['ld','ld32']
groups.update({key:[1,2,3] for key in linkers})
for folder in ['x80','pcc65','ansi','ports/pascal','ports/f77/src']:
    for path in (work/folder).rglob('*'):
        if path.suffix not in ('.h','.c','.inc'):continue
        s=path.read_text()
        for old,new in calls.items():s=s.replace(old,new)
        path.write_text(s)
for folder in [work,work/'ansi']:
    subprocess.run(['python3','pcc65/crossdecl.py'],cwd=folder,check=True)
    for h in ['fastalloc.h','faralloc.h']:
        (folder/'out/cross/x80'/h).write_text('#include "../../../x80/'+h+'"\n')
subprocess.run(['python3','pcc65/fastlr.py'],cwd=work,check=True)
# Regenerate the packed ANSI table from the same authoritative recipe.
recipe=Path('ports/ansi/build.sh').read_text().split("<<'PYFAST'")[1].split('PYFAST')[0]
subprocess.run(['python3','-c',recipe],cwd=work/'ansi',check=True)
shutil.copy(work/'ansi/pcc65/action-fast.h',work/'ansi/out/cross/pcc65')
subprocess.run(['python3','x80/opcodes.py'],cwd=work,check=True)
script='\n'.join(f'__rc{i} = {128+i if i<2 else 158+i};' for i in range(32))
for addr in [0x7000,0x8000]:
    (work/f'{addr}.ld').write_text(script+'''
SECTIONS {
 .text ADDR0 : { KEEP(*(.entry)) *(.text*) *(.rodata*) *(.data*) }
 .bss (NOLOAD) : { *(.bss*) *(.noinit*) *(COMMON) }
 _BSS_RUN__ = .;
 _BSS_SIZE__ = 0;
 endImage = .;
}
'''.replace('ADDR0',hex(addr)))
jobs={}
for n in 'pc pix pxp pasprof pasrt pasclean pascalc pasext pasxtype pasxgen pastype pasnum paswrap pasio paslayout pasdata pasflow pasparse pasbind pasgen paspost'.split():
    jobs[n]=['-DPASCAL_X80','ports/pascal/'+n+'.c']
f77=Path('ports/f77/tools/build-02714.py').read_text()
for name,source in ast.literal_eval(f77.split('for name,source in ')[1].split(':')[0]):
    # Use the same buffer and bank choices as the cc65 build.
    config=f77.split('    flags=')[1].split('    objects=')[0]
    scope=dict(name=name)
    exec('flags='+config.replace('\n    ','\n'),scope)
    jobs[name]=['-DF77_X80',*scope['flags'],'ports/f77/src/'+source+'.c']
    if name=='f77lex':jobs[name].append('ports/f77/src/cards.c')
for pre in ['','ansi/']:
    for n in 'pcc pcc1 pcc16 pcc2 pccg16 pccpack pccw pccx pcctypes pccrec pccframe'.split():
        dest=n if not pre else 'cca' if n=='pcc' else 'pca'+n[3:]
        path=pre+('x80/' if n in ('pcctypes','pccrec','pccframe') else 'out/cross/x80/')
        jobs[dest]=[path+n+'.c']
jobs['pcasig']=['ansi/x80/pcasig.c']
for n in ['c2','c2b','ccmode','as','ld','ld32','cpp','cc1']:jobs[n]=['x80/'+n+'.c']
for n in ('cksum','lex','yacc','strings'): 
    if n in sys.argv[1:]:jobs[n]=['x80/'+n+'.c']
for n in ('dd','tar','find','make','awk','grep'):
    if n in sys.argv[1:]:jobs[n]=['x80/re/driver.c' if n=='grep' else 'x80/'+n+'.c']
if 'awk' in sys.argv:
    import tools11
    tools11.prepare(work,jobs)
import pccpages
for key,(length,sets) in pccpages.maps.items():
    groups[key]=sets
disk=Volume(bytearray(Path(os.getenv('BASE_IMAGE','265bsd-02739.po')).read_bytes()))
folders={d:disk.entries(disk.entries(2)[d]) for d in ['lib','bin']}
def build(n):
    for ext in ('.bin','.ov'):
        (work/(n+ext)).unlink(missing_ok=True)
    inode=next((d[n] for d in folders.values() if n in d),None)
    if not inode:return n+' missing'
    old=disk.bytes(inode)
    addr=struct.unpack_from('<H',old,10)[0]
    if addr not in [28672,32768]:return n+' invalid'
    # Table caches must have 512 bytes after BSS. Adopt the wide
    # foreground loader for V7-only passes with no X80 scratch aliases.
    if n in ('f77rel','f77bound','f77io'):addr=0x7000
    if n in linkers:addr=0x7000
    if n in ('as','dd','awk'):addr=0x7000
    capacity=4608 if n in linkers else 1536
    window=49152-capacity if n in linkers else 0xa00
    if n in pccpages.maps:
        capacity=pccpages.maps[n][0]
        window=(0xbc00 if n=='pcc16' else 0xbdff if n in ('pcc','cca') else 0xc000)-capacity
        jobs[n]=[pccpages.generate(work,n,jobs[n][0])]
    if n=='f77sem':
        jobs[n]=[a.replace('PASS_BUFFER=512','PASS_BUFFER=256') for a in jobs[n]]
    args=['mos-common-clang','-mcpu=mos65c02','-Oz','-std=gnu11','-funsigned-char','-D__fastcall__=','-Ix80','-Iout','-Wno-unknown-pragmas','-Wno-deprecated-non-prototype','-Wno-incompatible-pointer-types','-nostdlib','-Wl,--gc-sections,-e,start,--mllvm=-enable-machine-outliner=always,--mllvm=-machine-outliner-reruns=4','-T',f'{addr}.ld','../gate.S','bridge.c','x80/lib.c',*jobs[n],'-lc','-lcrt','-o',n+'.elf']
    if n in 'f77io f77rel f77bound f77type f77decl f77share f77complex f77sem pascalc pasxtype pasxgen pastype pasnum pasgen pcc pcc1 pcc16 pcc2 pccg16 cca pca1 pca16 pcaw pccw c2 ld ld32 cc1'.split():
        args.append('-fno-inline-functions')
    if n in ('pascalc','pastype','pasnum','pasxgen'):args.append('-DSTREAM_SCRATCH')
    if n in linkers:args.append('-DPAGE_SIZE='+str(capacity))
    if n=='c2' or n in groups:
        ld=(work/f'{addr}.ld').read_text()
        if n=='c2':
            args.append('-DC2_WINDOW')
            ld=ld.replace('.bss (NOLOAD)', 'endImage = .; .bss 0xc00 (NOLOAD)').replace(' endImage = .;\n}', ' ASSERT(. <= 0xd00, "C2 scratch overflow")\n}')
        else:
            args.append('-Wl,--no-check-sections')
            if n in pccpages.maps:
                ld=ld.replace('*(.data*) }','*(.data*) page_bounds = .; '+ 'SHORT(0) '*(len(groups[n])+1)+'}')
            sections=[f' .ov{i} {window} : AT({0x10000+i*capacity}) {{ *(.ov{i}) }}' for i in range(1,len(groups[n])+1)]
            ld=ld.replace('\n}', '\n'+'\n'.join(sections)+'\n}')
        (work/(n+'.ld')).write_text(ld)
        args[args.index('-T')+1]=n+'.ld'
    if n=='as':
        import scanner
        scanner.prepare(work,args)
    with (work/(n+'.log')).open('w') as log:
        if subprocess.run(args,cwd=work,stdout=log,stderr=log).returncode:return n+' failed'
    elf=work/(n+'.elf')
    symbols=subprocess.check_output(['llvm-nm',elf],text=True)
    end=int(next(s.split()[0] for s in symbols.splitlines() if s.endswith(' endImage')),16)
    raw=work/(n+'.raw')
    subprocess.run(['llvm-objcopy','-O','binary','-j','.text',elf,raw],check=True)
    if n=='as':scanner.finish(work,raw,symbols)
    # Reserve one offset per overlay plus a sentinel. Fill them from the
    # final linked sections so page padding never causes extra V7 reads.
    if n in pccpages.maps:
        table=int(next(s.split()[0] for s in symbols.splitlines() if s.endswith(' page_bounds')),16)-addr
        resident=bytearray(raw.read_bytes())
        assert 0<=table<len(resident)
    if n in groups:
        packed=bytearray()
        for i in range(1,len(groups[n])+1):
            page=work/(n+str(i)+'.page')
            subprocess.run(['llvm-objcopy','-O','binary','-j',f'.ov{i}',elf,page],check=True)
            data=page.read_bytes()
            if not 0<len(data)<=capacity:return f'{n} page {i} size {len(data)}'
            length=capacity
            if n in pccpages.maps:
                length=(len(data)+511)&~511
                struct.pack_into('<H',resident,table+i*2,len(packed)+length)
            packed.extend(data.ljust(length,b'\0'))
        if n in pccpages.maps:raw.write_bytes(resident)
        (work/(n+'.ov')).write_bytes(packed)
    if n in linkers and end+512>window:return f'{n} overflow {end+512-window}'
    if n in pccpages.maps:
        if end>window:return f'{n} overflow {end-window}'
    if end>0xc000:return f'{n} overflow {end-49152}'
    blob=image(raw.read_bytes(),4,entry=addr)
    (work/(n+'.bin')).write_bytes(blob)
    margin=49152-end
    if n in pccpages.maps or n in linkers:margin=window-end
    return f'{n} ok {len(old)} {len(blob)} {margin}'
with concurrent.futures.ThreadPoolExecutor(5) as pool:
    for row in pool.map(build,sys.argv[1:] or jobs):print(row,flush=True)
