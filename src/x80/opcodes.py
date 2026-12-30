"""Generate the W65C02 table by opcode, omitting reserved NOP aliases."""
from pathlib import Path
modes="imp acc imm zp zpx zpy abs ax ay ix iy ind zi ai rel bit".split()
rows="""
brk ora.ix - - tsb.zp ora.zp asl.zp rmb0.zp php ora.imm asl.acc - tsb.abs ora.abs asl.abs bbr0.bit
bpl.rel ora.iy ora.zi - trb.zp ora.zpx asl.zpx rmb1.zp clc ora.ay inc.acc - trb.abs ora.ax asl.ax bbr1.bit
jsr.abs and.ix - - bit.zp and.zp rol.zp rmb2.zp plp and.imm rol.acc - bit.abs and.abs rol.abs bbr2.bit
bmi.rel and.iy and.zi - bit.zpx and.zpx rol.zpx rmb3.zp sec and.ay dec.acc - bit.ax and.ax rol.ax bbr3.bit
rti eor.ix - - - eor.zp lsr.zp rmb4.zp pha eor.imm lsr.acc - jmp.abs eor.abs lsr.abs bbr4.bit
bvc.rel eor.iy eor.zi - - eor.zpx lsr.zpx rmb5.zp cli eor.ay phy - - eor.ax lsr.ax bbr5.bit
rts adc.ix - - stz.zp adc.zp ror.zp rmb6.zp pla adc.imm ror.acc - jmp.ind adc.abs ror.abs bbr6.bit
bvs.rel adc.iy adc.zi - stz.zpx adc.zpx ror.zpx rmb7.zp sei adc.ay ply - jmp.ai adc.ax ror.ax bbr7.bit
bra.rel sta.ix - - sty.zp sta.zp stx.zp smb0.zp dey bit.imm txa - sty.abs sta.abs stx.abs bbs0.bit
bcc.rel sta.iy sta.zi - sty.zpx sta.zpx stx.zpy smb1.zp tya sta.ay txs - stz.abs sta.ax stz.ax bbs1.bit
ldy.imm lda.ix ldx.imm - ldy.zp lda.zp ldx.zp smb2.zp tay lda.imm tax - ldy.abs lda.abs ldx.abs bbs2.bit
bcs.rel lda.iy lda.zi - ldy.zpx lda.zpx ldx.zpy smb3.zp clv lda.ay tsx - ldy.ax lda.ax ldx.ay bbs3.bit
cpy.imm cmp.ix - - cpy.zp cmp.zp dec.zp smb4.zp iny cmp.imm dex wai cpy.abs cmp.abs dec.abs bbs4.bit
bne.rel cmp.iy cmp.zi - - cmp.zpx dec.zpx smb5.zp cld cmp.ay phx stp - cmp.ax dec.ax bbs5.bit
cpx.imm sbc.ix - - cpx.zp sbc.zp inc.zp smb6.zp inx sbc.imm nop - cpx.abs sbc.abs inc.abs bbs6.bit
beq.rel sbc.iy sbc.zi - - sbc.zpx inc.zpx smb7.zp sed sbc.ay plx - - sbc.ax inc.ax bbs7.bit
""".strip().splitlines()
assert len(rows)==16 and all(len(r.split())==16 for r in rows)
# Find each mnemonic once per instruction. $02 is a reserved opcode,
# so it can also mark an invalid addressing mode (BRK itself is $00).
missing = 2
groups = {}
for code, op in enumerate(" ".join(rows).split()):
    if op == "-":
        continue
    name, _, mode = op.partition(".")
    values = groups.setdefault(name, [missing] * len(modes))
    i = modes.index(mode or "imp")
    assert code != missing and values[i] == missing and len(name) in (3, 4)
    values[i] = code

# Direct mnemonic dispatch. The four bit families share one entry
# each. Their trailing digit is encoded in bits 4..6 of the opcode.
heads = [0] * 256
mode_codes = []
entries = [(0, 0, 0, 0)]
assert len(groups) < 256 and len(modes) == 16
for name,values in groups.items():
    a,b,c,d = map(ord,name.ljust(4,chr(0)))
    if d:
        assert name[:3] in ("bbr","bbs","rmb","smb")
        if name[3]!="0":
            base=groups[name[:3]+"0"]
            assert values==[v if v==missing else v+16*int(name[3]) for v in base]
            continue
    key = ((a ^ (9*b)) + 2*c + (6 if d else 0)) & 255
    assert heads[key] == 0, name
    heads[key] = len(entries)
    used = [i for i,opcode in enumerate(values) if opcode != missing]
    if len(used)==1 and modes[used[0]] in ("imp","bit","rel","zp"):
        kind=used[0]
        arg=values[kind]
    else:
        # Indirect and indexed addressing stop at AI. REL and BIT
        # never use this table. Share identical tails on word boundaries
        # so the native addressing code only needs one left shift.
        assert values[14:]==[missing,missing]
        row=values[:14]
        start=len(mode_codes)
        for pos in range(max(0,start-12),start,2):
            if mode_codes[pos:]==row[:start-pos]:
                start=pos
                break
        assert start%2==0 and start//2<256
        kind,arg=255,start//2
        mode_codes[start:]=row
    entries.append((b,c | (128 if d else 0),kind,arg))

with Path("out/ops.inc").open("w") as f:
    for label,values in zip(["dispatch","second","third","kind","opcode"],
                            [heads,*zip(*entries)]):
        print(label+":",file=f)
        for i in range(0,len(values),16):
            print("  .byte "+",".join(map(str,values[i:i+16])),file=f)

with Path("out/ops.h").open("w") as f:
    print("enum {" + ",".join(m.upper() for m in modes) + "};", file=f)
    print("#define MISSING",missing,file=f)
    print("static const u8 modeCodes[]={",file=f)
    for i in range(0,len(mode_codes),16):
        print(",".join(map(str,mode_codes[i:i+16]))+",",file=f)
    print("};",file=f)
