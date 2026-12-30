"""Validate guest results before reporting timings."""
import csv,json
from statistics import median
from pathlib import Path
root=Path(__file__).parent
def read(path):
    sizes,times,outputs={},{},{}
    for line in path.read_text().splitlines():
        if line.startswith('SIZE '):
            _,name,n=line.split()
            sizes[name]=int(n)
        if line.startswith('MEASURE '):
            _,name,t,reply=line.split(' ',3)
            times[name]=int(t)
            outputs[name]=json.loads(reply).removesuffix('# _').rstrip()
        if line.startswith('FILE '):
            _,name,size,signature=line.split()
            outputs[name]=(int(size),signature)
    assert sizes.keys()==times.keys()
    return sizes,times,outputs
with (root/'Utilitaires-LLVM-WIP11.csv').open('w') as stream:
    writer=csv.writer(stream)
    writer.writerow('KiB programme repetitions cc65_octets LLVM_octets overlay_cc65 overlay_LLVM cc65_us LLVM_us gain_pct'.split())
    for b in (1,31):
        for grammar in (False,True):
            pairs=[]
            for r in range(1,4):
                files=[f'grammar-{p}-{b}.log' if r==1 else f'grammar-{p}-{b}-{r}.log' for p in ('stock','gram')] if grammar else [f'{p}-{b}-{r}.log' for p in ('stock','llvm')]
                old,new=[read(root/f) for f in files]
                assert old[2]==new[2],files
                assert len(old[2])==(4 if grammar else 13)
                assert all(not old[2][k] for k in (['lex','yacc'] if grammar else ['cmp','tar']))
                pairs.append((old,new))
            for n in old[0]:
                a,z=[median(p[j][1][n] for p in pairs) for j in (0,1)]
                writer.writerow([(b+1)*64,n,len(pairs),old[0][n],new[0][n],13056 if n=='sed' else 0,17152 if n=='sed' else 0,a,z,round(100*(a-z)/a,2)])
with (root/'Reecritures-V7-WIP11.csv').open('w') as stream:
    writer=csv.writer(stream)
    writer.writerow('KiB essai WIP10_secteurs WIP11_secteurs WIP10_us WIP11_us'.split())
    for b in (1,31):
        vals=[]
        for v in (10,11):
            lines=(root/f'stage{v}/rewrite{b}.log').read_text().splitlines()
            assert lines.count('run bulk4test => BULKPASS')==3
            vals.append({(int(t),int(i)):(int(w),int(dt)) for _,t,op,i,dt,w in
                (x.split() for x in lines if x.startswith('BLOCK ')) if op=='4' and int(i)>0})
        for trial in (1,2,3):
            writer.writerow([(b+1)*64,trial,*[sum(d[trial,i][j] for i in range(1,17)) for j in (0,1) for d in vals]])
