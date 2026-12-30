"""Resolve all banked objects against cc65 and the target runtime.

Only a successful link is usable. Unresolved APIs are reported by ld65.
"""
from pathlib import Path
import sys,subprocess,json
from pages import assembly
from runtime import bank_runtime,groups,gate_archive
here=Path(__file__).parent.resolve()
root=here.parents[1]
src=Path(sys.argv[1]).resolve()/'banks'
table=json.loads((src/'functions.json').read_text())
count=json.loads((src/'layout.json').read_text())['banks']
units=(here/'units').read_text().split()
units.extend('bsd_'+name for name in (here/'adapters').read_text().split())
code=['.setcpu "65C02"','.autoimport on', '.export callback_base,callback_count',
      f'callback_base={count}',f'callback_count={len(table)}']
for n,(unit,name,bank,label) in enumerate(table):
    if name=='_main':
        code.extend(['.segment "CODE"','.export _gnu_main','_gnu_main: jsr mp_call',f'.word {bank},{label}','rts'])
    if n%512==0 or name=="_main":
        code.append(f'.segment "MP{count+n//512}"')
    code.append(f'.word {bank},{label}')
first=count+(len(table)+511)//512
pages, page_count=assembly(src,first)
code.extend(pages)
runtime_start=first+page_count
code.extend([".export ovpage: absolute", f"ovpage={runtime_start+len(groups)}"])
runtime_objects, wrappers=bank_runtime(src,runtime_start)
gates=gate_archive(src,wrappers)
if '--direct' in sys.argv:
    code.append('BASH_STACK=1')
    code.append(f'DIRECT_COUNT={count}')
    code.append('WORD_CALLBACKS=1')
    code.append((here/'direct.s').read_text())
    code.append('.importzp ptr1, sp, regsave')
    from fuse import helpers
    code.extend(helpers())
    for name in json.loads((src/'vectors.json').read_text()):
        if name == 'load_pair':
            code.append(' jmp $9ae9')
        elif name == 'store_pair':
            code.extend([' sta ptr1',' stx ptr1+1',' rts'])
        elif name == 'reserved_pair':
            continue
        elif ' ' in name:
            code.extend([' '+name,' rts'])
        else:
            code.append(' jmp '+name)
    code.append('.segment "CODE"')
code.extend(['INDIRECT=1' ,(root/'bin-src/mp/gate.s').read_text()])
code.append((here/'jump.s').read_text())
(src/'calls.s').write_text('\n'.join(code)+'\n')
subprocess.run(['ca65','--cpu','65c02','calls.s','-o','calls.o'],cwd=src,check=True)
cfg=(root/'bin-src/user.cfg').read_text().replace('size=$1B80','size=$1000,fill=yes')
areas=[]
segments=[]
cfg=cfg.replace(' CODE: load=RAM',' ONCE: load=RAM,type=ro;\n CODE: load=RAM')
for n in range(runtime_start+len(groups)+1):
    areas.append(f' W{n}: file="bank{n}",start=$9000,size=$800,fill=yes;')
    segment=f'R{n:03d}' if n>=runtime_start else f'MP{n}'
    if n==runtime_start+len(groups): segment="FASTOV"
    segments.append(f' {segment}: load=W{n},type=ro;')
cfg="SYMBOLS { __STACKSIZE__: type=weak,value=$0300; }\n"+cfg
cfg=cfg.replace('MEMORY {','MEMORY {\n'+'\n'.join(areas))
cfg=cfg.replace('SEGMENTS {','SEGMENTS {\n'+'\n'.join(segments))
(src/'gnu.cfg').write_text(cfg)
objects=[n.replace('/','_')+'.o' for n in units]
# Link the native adapters explicitly so the generic none.lib does not
# silently supply a host-independent fallback for a kernel operation.
(src/'gnu_start.s').write_text('.import initheap\n'+(root/'bin-src/mp/start.s').read_text().replace('lda #$9b','lda #$ff').replace('jsr _entry',
    'jsr initheap\n        lda #$80\n        sta sp+1\n        jsr _entry'))
subprocess.run(['ca65','--cpu','65c02',src/'gnu_start.s','-o','bsd_start.o'],cwd=src,check=True)
adapters=['bsd_start.o']
for name in ['syscalls.s','pager.s','notify.s']:
    obj='bsd_'+name+'.o'
    if name=="pager.s" and "--direct" in sys.argv:
        subprocess.run(["ca65","--cpu","65c02","-D",f"FIRST_TABLE={count}",
                        "-D",f"CALLBACK_PAGES={first-count}",
                        "-D",f"TABLE_COUNT={runtime_start-count}","-o",obj,here/"word.s"],cwd=src,check=True)
        adapters.append(obj)
        continue
    if name=="notify.s" and "--aux" in sys.argv:
        obj="aux_notify.o"
        subprocess.run(["ca65","--cpu","65c02","-D","AUX_GUEST=1","-o",obj,here/name],cwd=src,check=True)
        adapters.append(obj)
        continue
    subprocess.run(['cl65','-t','none','--cpu','65c02','-I',here,'-Os',
                    '-c','-o',obj,here/name],cwd=src,check=True)
    adapters.append(obj)

def link(config,output,extra):
    with (src/(output+'.log')).open('w') as log:
        return subprocess.run(['ld65','-C',config,'-m',output+'.map','-o',output,
            'calls.o',*objects,*runtime_objects,*adapters,*extra,gates,'resident.lib',gates,'resident.lib'],cwd=src,stdout=log,
            stderr=subprocess.STDOUT).returncode

if '--aux' in sys.argv:
    from aux import build
    build(cfg,src,runtime_start+len(groups)+1,objects,link,count if '--direct' in sys.argv else 0)
    sys.exit(0)

if '--layout' in sys.argv:
    from layout import layout
    layout(cfg,src,runtime_start+len(groups)+1,link)
    sys.exit(0)

if '--audit' in sys.argv:
    # Separate diagnostic memory area. Never package the audit output.
    import re
    diagnostic=cfg.replace('start=$8000,size=$1000','start=$0200,size=$fe00')
    (src/'audit.cfg').write_text(diagnostic)
    rc=link('audit.cfg','audit',[])
    report=(src/'audit.log').read_text()
    missing=re.findall(r"Unresolved external '([^']+)'",report)
    print(len(missing),'unresolved symbols',*missing)
    if rc and not missing:print(report[-800:])
    sys.exit(rc)
sys.exit(link('gnu.cfg','resident',sys.argv[2:]))
