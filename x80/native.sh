# La table des adresses dépend de l'édition de liens du runtime.
set -e
cc65 -t none --cpu 65c02 -Os x80/crt65.c -o out/crt65.s
ca65 out/crt65.s -o out/crt65.o
ld65 -C x80/crt65.cfg -Ln out/crt65.lbl -m out/crt65.map -o out/crt65 out/xstart.o out/crt65.o out/libx80.a none.lib
python3 - <<'PY'
from pathlib import Path
functions={}
for row in Path('out/crt65.lbl').read_text().splitlines():
    _,address,name=row.split()
    if name.startswith('._rt'):
        functions[name[4:]]=int(address,16)
ops='LEA IMM JMP JSR BZ BNZ ENT ADJ LEV LI LC SI SC PSH OR XOR AND EQ NE LT GT LE GE SHL SHR ADD SUB MUL DIV MOD OPEN READ CLOS PRTF MALC FREE MSET MCMP EXIT'.split()
targets=[functions.get(op,0) for op in ops]
assert targets.count(0)==9
Path('out/runtime.h').write_text('static const u16 fn[]={'+','.join(map(str,targets))+'};\n#define TRUTH '+str(functions['TRUE'])+'\n')
PY
cc65 -I out -t none --cpu 65c02 -Os x80/c65.c -o out/c65.s
ca65 out/c65.s -o out/c65.o
ld65 -C x80/x.cfg -m out/c65.map -o out/c65 out/xstart.o out/c65.o out/libx80.a none.lib
