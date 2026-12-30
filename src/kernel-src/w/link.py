"""Adapter les fonctions LLVM-MOS à l'assembleur et au placement de 0.27.34."""
from pathlib import Path
import re
src=Path('ref/process.s').read_text()
asm=Path('w/id.s').read_text()
asm+=Path('w/leaf.s').read_text()
for name in ['identityCall','service','lookupPid','handlerIndex','validPath']:
    body=asm.split('\n'+name+':',1)[1].split('.Lfunc_end',1)[0]
    body=body.replace('.LBB','LBB').replace('mos16lo(','<(').replace('mos16hi(','>(')
    for symbol in 'tasks owners copyGroups pid caller dispatchCall identityCall maxproc suDepth identities'.split():
        body=re.sub(r'\b'+symbol+r'\b','_'+symbol,body)
    for i in range(2,14):
        reg='ptr%d+%d'%(i//2,i%2) if i<10 else 'tmp%d'%(i-9)
        body=re.sub(r'__rc%d\b'%i,reg,body)
    assert '__rc' not in body
    if name in ('lookupPid','handlerIndex','validPath'):
        body=body.replace('\trts','\tldx #0\n\trts')
    start=src.index('.proc\t_'+name+':')
    begin=src.index('\n',src.index('.segment',start))
    end=src.index('.endproc',begin)
    if name=='handlerIndex':
        body='.segment "PROCEX"\n'+body
    if name=='service':
        body='.segment "RTCIO"\n'+body
    if body.startswith('.segment'):
        directive,body=body.split('\n',1)
        src=src[:start]+directive+'\n'+src[start:begin].split('\n')[0]+ '\n'+body+'\n'+src[end:]
        continue
    src=src[:begin]+'\n'+body+'\n'+src[end:]
Path('out/process.s').write_text(src+Path('w/groups.s').read_text()+'\n.export _owners,_service,_identityCall,_dispatchCall\n')
