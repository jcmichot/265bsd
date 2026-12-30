"""Generate main-data gates for cc65 MP and MB code segments."""
import re
import subprocess
from pathlib import Path

def compile_unit(source,obj,flags,kind):
    tmp=Path(obj).with_suffix('.s')
    subprocess.run(['cc65','-t','none','--cpu','65c02','-Os',*flags,'-o',tmp,source],check=True)
    lines=tmp.read_text().splitlines()
    out=['.import bank_enter']
    active=False
    for line in lines:
        seg=re.match(r'^\.segment\s+"([^"]+)"',line)
        if seg:
            active=bool(re.fullmatch(kind+r'\d+',seg[1]))
        func=re.match(r'^\.proc\s+(\w+):',line)
        if active and func:
            # Function pointers always name resident stubs. The real
            # target is linked at its RAMWorks address.
            name=func[1]
            out.extend(['.pushseg','.segment "CODE"',name+':',
                        ' sta bank_a',' lda #<body'+name,' sta bank_pc',
                        ' lda #>body'+name,' sta bank_pc+1',' jmp bank_enter',
                        '.popseg'])
            line=line.replace(name+':','body'+name+':')
        if active:
            ins=re.match(r'^(?:(\w+):)?\s+([a-z]+)\s*(.*?)\s*$',line)
            if ins:
                label,op,arg=ins.groups()
                if label: out.append(label+':')
                if op in ('beq','bne','bcc','bcs','bmi','bpl','bvc','bvs'): op='j'+op[1:]
                if op=='bra': op='jmp'
                local=arg.startswith('L') and op in ('jmp','bra')
                if op in ('jeq','jne','jcs','jcc','jmi','jpl','jvc','jvs') and not arg.startswith('L'):
                    inverse=dict(zip(('eq','ne','cs','cc','mi','pl','vc','vs'),('ne','eq','cc','cs','pl','mi','vs','vc')))
                    out.append(' b'+inverse[op[1:]]+' :+')
                    out.extend([' jsr $40',' jmp '+arg,':'])
                    continue
                if op=='rts':
                    line=' jmp $46'
                elif op in ('jsr','jmp') and not local:
                    line=' jsr $40\n '+op+' '+arg
                elif (arg and not local and op[0] not in 'bj' and arg!='a'
                      and not arg.startswith(('#','ptr','regsave','sp','sreg','tmp','regbank'))):
                    # Always three inline bytes. Indexed indirect and
                    # zero-page operands are padded with a real NOP.
                    line=f' jsr $40\n: {op} {arg}\n .res 3-(*-:-),$ea'
                else:
                    line=' '+op+' '+arg
        out.append(line)
    tmp.write_text('.import bank_a,bank_pc\n'+'\n'.join(out)+'\n')
    subprocess.run(['ca65','--cpu','65c02',tmp,'-o',obj],check=True)
