"""Conserver la trame cc65. Les appels sans paramètre sont des points
d'insertion explicites pour les transferts de registres inter-ABI."""
from pathlib import Path
import re
p=Path('out/v7.s')
src=p.read_text()
asm=Path('w/inode.s').read_text()
for name in ('accessLocal','inode'):
    code=asm.split('\n'+name+':',1)[1].split('.Lfunc_end',1)[0].replace('.LBB','bridgeBB')
    assert '__rc' not in code
    code=re.sub(r'\b(invalidateNames|syncblk|userID|hotIno|joinSector)\b',r'_\1',code)
    if name=='accessLocal':
        # Garder le bit demandé sur la pile matérielle. L'adresse du cache
        # est toujours en RAM haute, son octet haut suffit pour tester NULL.
        code='    pha\n'+code.replace('jsr\tcheckIno','''jsr ldax0sp
    jsr _inodeAddress
    sta ptr1
    stx ptr1+1
    txa''').replace('jmp\tcheckBits','''lda ptr1
    sta (sp)
    ldy #1
    txa
    sta (sp),y
    pla
    jmp _allowed''').replace('\trts','\tply\n    ldx #0\n    jmp incsp2')
    else:
        # Trame [node,ino] remplacée sur place par [node,adresse cache].
        code=code.replace('jsr\tfetchIno','jsr resolve').replace('jsr\tisDir','''jsr ldax0sp
    sta ptr1
    stx ptr1+1
    ldy #1
    lda (ptr1),y
    and #$40''').replace('jsr\tmarkTime','''jsr ldax0sp
    jsr _stamp''').replace('jsr\tread64','''jsr pointers
readLoop:
    lda (ptr2),y
    sta (ptr1),y
    dey
    bpl readLoop''').replace('jsr\twrite64','''jsr pointers
writeLoop:
    lda (ptr1),y
    sta (ptr2),y
    dey
    bpl writeLoop''').replace('\trts','\tldx #0\n    jmp incsp4')
        code+="""
resolve:
    ldy #3
    jsr ldaxysp
    jsr _inodeAddress
    ldy #2
    sta (sp),y
    iny
    txa
    sta (sp),y
    rts
pointers:
    jsr ldax0sp
    sta ptr1
    stx ptr1+1
    ldy #3
    jsr ldaxysp
    sta ptr2
    stx ptr2+1
    ldy #63
    rts
"""
    a=src.index('.proc\t_'+name+':')
    b=src.index('.endproc',a)
    src=src[:a]+'.proc _'+name+'\n'+code+'\n'+src[b:]
p.write_text(src)

