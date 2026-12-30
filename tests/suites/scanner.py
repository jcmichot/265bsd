"""Resolve ca65 scanner imports from the linked LLVM-MOS executable."""
from pathlib import Path
import subprocess,re
imports='p word textBlock wordLen opCode fail cursor limit pass pc section object fill flushBlock'.split()

def link(work,values):
    # The scanner is leaf assembly or tail-calls fail/flushBlock. Its
    # byte arguments use A. Adapt cc65 pointer results to MOS rc2/rc3.
    src=(work/'x80/aslex.s').read_text()
    src=re.sub(r'^\.import.*$','',src,flags=re.M)
    src=src.replace('.export _word := $73b0','').replace('$7100,x','_textBlock,x').replace('$7200,x','_textBlock+256,x')
    src=src.replace('jmp _fail','sta $a0\n    stx $a1\n    jmp _fail')
    # Both the found and not-found paths return a pointer.
    before,rest=src.split('.proc _nextLine')
    body,after=rest.split('.endproc',1)
    src=before+'.proc _nextLine'+body.replace('rts','sta $a0\n    stx $a1\n    rts')+'.endproc'+after
    zp='ptr1 ptr2 tmp1 tmp2 tmp3 tmp4'.split()
    fixed=dict(zip(zp,[0x88,0x8a,0x8c,0x8d,0x8e,0x8f]))
    fixed.update({'_'+key:values.get(key,0x8000) for key in imports})
    (work/'scanner.s').write_text(''.join(f'{k} = {v}\n' for k,v in fixed.items())+src)
    subprocess.run(['ca65','-I','out','scanner.s','-o','scanner.o'],cwd=work,check=True)
    subprocess.run(['ld65','-t','none','--start-addr','0x7006','scanner.o','-o','scanner.bin','-Ln','scanner.lbl'],cwd=work,check=True)
    return {r.split()[2][2:]:int(r.split()[1],16) for r in (work/'scanner.lbl').read_text().splitlines() if r.startswith('al ') and not '.__' in r}

def prepare(work,args):
    names=link(work,{})
    (work/'scanner.base').write_bytes((work/'scanner.bin').read_bytes())
    ld=(work/'28672.ld').read_text()
    ld=ld.replace('KEEP(*(.entry))','KEEP(*(.entry))')
    (work/'as.ld').write_text(ld+'\n'+''.join(f'{k} = {v};\n' for k,v in names.items()))
    args[args.index('-T')+1]='as.ld'
    args.extend(['-DSCANNER','-fno-inline-functions']+['-Wl,-u,'+key for key in imports])

def finish(work,raw,symbols):
    values={s.split()[2]:int(s.split()[0],16) for s in symbols.splitlines() if len(s.split())==3}
    assert set(imports)<=values.keys()
    link(work,values)
    data=(work/'scanner.bin').read_bytes()
    blob=raw.read_bytes()
    assert data==blob[6:6+len(data)] or len(data)==len((work/'scanner.base').read_bytes())
    raw.write_bytes(blob[:6]+data+blob[6+len(data):])
