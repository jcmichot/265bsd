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
with Path("out/ops.h").open("w") as f:
    print("enum {"+",".join(m.upper() for m in modes)+"};",file=f)
    print("static const Op ops[]={",file=f)
    for code,op in enumerate(" ".join(rows).split()):
        if op=="-":continue
        name,_,mode=op.partition('.')
        print('{"%s",%s,0x%02x},'%(name,mode.upper() or "IMP",code),file=f)
    print("};",file=f)
    # Chain collisions by one-based opcode table index. No initialization
    # loop is needed on the target. Keep the original table order.
    heads = [0] * 256
    links = []
    for op in " ".join(rows).split():
        if op == "-":
            continue
        name, _, mode = op.partition(".")
        a,b,c = map(ord,name[:3])
        key = (a + b*4 + c*16 + modes.index(mode or "imp")) & 255
        links.append(heads[key])
        heads[key] = len(links)
    assert len(links) < 256
    for name, items in [("opcodeHead",heads),("opcodeNext",links)]:
        print("static const u8 "+name+"[]={"+",".join(map(str,items))+"};",file=f)
