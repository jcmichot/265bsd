"""Intégration des routines V7 et du contrôle de résidence de process.c."""
from pathlib import Path
import re

def llvm(unit,name):
    text=Path('w/'+unit+'.s').read_text()
    s=text.split('\n'+name+':',1)[1].split('.Lfunc_end',1)[0]
    s=s.replace('.LBB','localBB').replace('mos16lo(','<(').replace('mos16hi(','>(')
    s=re.sub(r'\b(tasks|maxproc|parent|leaf)\b',r'_\1',s)
    for i in range(2,10):
        s=re.sub(r'__rc%d\b'%i,'ptr%d+%d'%(i//2,i%2),s)
    assert '__rc' not in s and 'jsr' not in s
    return s

def compact(s):
    # Les sauts purs générés par outline.py peuvent viser directement
    # leur destination. Garder les autres séquences intactes.
    pat=r'^(outlined\w+):\n[ \t]*jmp[ \t]+(outlined\w+)\n'
    while (m:=re.search(pat,s,re.M)):
        old,new=m.groups()
        assert old!=new
        s=s[:m.start()]+s[m.end():]
        s=re.sub(r'\b'+old+r'\b',new,s)
    return s

p=Path('out/process.s')
s=p.read_text()
a=s.index('L0AAC:')
b=s.index('jsr outlinedPROC11626_124',a)
# Maintenir la politique native. Pour les anciennes images vérifier
# tous les slots avant la reprise. Le test de retry reste commun.
s=s[:a]+'''L0AAC: ldy _pid
    lda _native,y
    bne :+
    lda $9f02
    beq L0AB5
    jsr _alone
    beq L0AB5
:   '''+s[b:]
s+='\n.segment "PROC"\n.proc _alone\n'+llvm('leaf','alone')+'\n.endproc\n'
p.write_text(compact(s))
s=Path('ref/v7.s').read_text()
for name in ['entry','reservedNet']:
    a=s.index('.proc\t_'+name+':')
    b=s.index('.endproc',a)
    body=llvm('v7mos',name)
    if name=='entry':
        # cc65 fournit ino dans A/X et ent sur la pile logicielle.
        body="""
    pha
    lda (sp)
    sta ptr1
    ldy #1
    lda (sp),y
    sta ptr1+1
    txa
    sta (ptr1),y
    pla
    sta (ptr1)
"""+body.replace('ldy\t#0','ldy #2').replace('cpy\t#14','cpy #16').replace('_leaf,y','_leaf-2,y').replace('rts','jmp incsp2')
    else:
        body='.segment "KCONST"\n'+body.replace('rts','ldx #0\n    rts')
        body=body.replace('ldx\t_parent+1\n\tlda\t#0\n\tcpx\t#0','lda #0\n    ldx _parent+1')
    s=s[:a]+('.segment "KCONST"\n' if name=='reservedNet' else '')+'.proc _'+name+'\n'+body+'\n'+s[b:]
Path('out/v7.s').write_text(compact(s))
Path('out/kernel.s').write_text(compact(Path('ref/kernel.s').read_text()))
# copyGroups ne modifie que ptr1. Le poids faible réel est encore
# dans ptr4+1. Éviter la seconde lecture du numéro et de caller.
s=p.read_text()
a=s.index('LBB1_12:',s.index('.proc\t_identityCall:'))
b=s.index('LBB1_15:',a)
assert 'lda\t(ptr1+0),y' in s[a:b] and 'ptr4' not in Path('w/groups.s').read_text()
p.write_text(s[:a]+'LBB1_12:\n    lda ptr4+1\n    rts\n'+s[b:])
