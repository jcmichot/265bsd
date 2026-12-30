"""Link a test image from the same translation units and bank assignment."""
from pathlib import Path
import sys,subprocess,re,json
base=Path(__file__).parent.resolve()
root=base.parents[1]
src=Path(sys.argv[1]).resolve()/'banks'
table=json.loads((src/'functions.json').read_text())
count=json.loads((src/'layout.json').read_text())['banks']
chosen=['_rl_forward_word','_rl_backward_word','_rl_alphabetic']
code=['.setcpu "65C02"','.autoimport on','.macpack longbranch',
      '.importzp sp, sreg, regsave, regbank,tmp1,tmp2,tmp3,tmp4,ptr1,ptr2,ptr3,ptr4',
      '.segment "DATA"','_pathname_alphabetic_chars: .word 0',
      '.export callback_base, callback_count',f'callback_base={count}',f'callback_count={len(table)}']
for index,(unit,name,bank,label) in enumerate(table):
    if name not in chosen:continue
    body=(src/(unit.replace('/','_')+'.s')).read_text().split('.proc '+label+': near')[1].split('.endproc')[0]
    code.extend([f'.segment "MP{bank}"',f'.proc {label}: near',body,'.endproc'])
    if name==chosen[0]:
        code.extend(['.segment "CODE"','.export _move_word, _callback_word',
                     '_move_word: jsr mp_call',f'.word {bank},{label}','rts',
                     '_callback_word: pha',f'lda #<({0xd000+index})','sta jmpvec+1',
                     f'lda #>({0xd000+index})','sta jmpvec+2','pla','jmp mp_vec',
                     f'.segment "MP{count+index//512}"',f'.res {index%512*4},0',f'.word {bank},{label}'])
code.extend(['INDIRECT=1',(root/'bin-src/mp/gate.s').read_text()])
(src/'test.s').write_text('\n'.join(code)+'\n')
subprocess.run([sys.executable,root/'bin-src/mp/build.py','--banks',str(count+(len(table)+511)//512),
                '-o',src/'test.mp',base/'probe.c',src/'test.s'],check=True)
subprocess.run([sys.executable,root/'bin-src/mp/build.py','--banks','2',
                '-o',src/'abi.mp',base/'abi-test.c',base/'process.c',base/'io.c',base/'syscalls.s'],check=True)
subprocess.run([sys.executable,root/'bin-src/mp/build.py','--banks','1',
                '-o',src/'files.mp',base/'files-test.c',base/'files.c',base/'io.c',base/'syscalls.s'],check=True)
subprocess.run([sys.executable,root/'bin-src/mp/build.py','--banks','1',
                '-o',src/'entry.mp',base/'entry-test.c',base/'entry.c',base/'system.c',
                base/'io.c',base/'syscalls.s'],check=True)

from pages import assembly
pages, size=assembly(src,1)
words=(src.parent/'parser.bin').stat().st_size//2
pages.extend(['.export mp_current, _mp_current, _parser_words',
              '.segment "DATA"','mp_current:', '_mp_current: .word $ffff',
              f'_parser_words: .word {words}'])
(src/'pages.s').write_text('\n'.join(pages)+'\n')
subprocess.run([sys.executable,root/'bin-src/mp/build.py','--banks',str(size+1),
                '-o',src/'pages.mp',base/'pages-test.c',base/'pager.s',src/'pages.s',
                base/'io.c',base/'syscalls.s'],check=True)

from runtime import bank_runtime
objects, gate=bank_runtime(src,1,['strtol atoi','lmul mul'])
gate.extend(['.setcpu "65C02"', '.autoimport on',(root/'bin-src/mp/gate.s').read_text(),
             '.export _mp_current','_mp_current=mp_current'])
(src/'rt.s').write_text('\n'.join(gate)+'\n')
subprocess.run([sys.executable,root/'bin-src/mp/build.py','--banks','3',
                '-o',src/'rt.mp',base/'runtime-test.c',src/'rt.s',
                *(src/n for n in objects)],check=True)

subprocess.run([sys.executable,root/'bin-src/mp/build.py','--banks','1',
                '-o',src/'sig.mp',base/'signals-test.c',base/'signals.c',
                base/'notify.s',base/'syscalls.s'],check=True)

subprocess.run([sys.executable,root/'bin-src/mp/build.py','--banks','1',
                '-o',src/'tty.mp',base/'tty-test.c',base/'tty.c',
                base/'io.c',base/'syscalls.s'],check=True)

# Compare all logical pages against the actual linked GNU image.
data=(src/'data.bin').read_bytes()
assert len(data)==65536
subprocess.run([sys.executable,root/'bin-src/mp/build.py','--banks','32',
                '-o',src/'data.mp',base/'data-test.c',base/'data.c',
                base/'syscalls.s'],check=True)
image=(src/'data.mp').read_bytes()
assert len(image)==4112+len(data)
(src/'data.mp').write_bytes(image[:4112]+data)
