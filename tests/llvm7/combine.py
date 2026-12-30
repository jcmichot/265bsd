"""Comparer les médianes de WIP6 et WIP7 sans additionner les médianes."""
from pathlib import Path
import csv,statistics
root=Path('w')
def read(name):
    with (root/name).open() as f:return list(csv.DictReader(f))
def samples(version,mem):
    b=mem//64-1
    log=(root/f'bulk-{version}-{b}.log').read_text()
    assert log.count('run bulk4test => BULKPASS')==3
    vals={}
    for l in log.splitlines():
        if l.startswith('BLOCK '):
            _,trial,op,idx,time=l.split()
            vals[int(trial),int(op),int(idx)]=int(time)
    assert len(vals)==288
    return vals
def collect(version,mem):
    prefix='prev-' if version=='stage6' else ''
    result={}
    for r in read(prefix+'median.csv'):
        if int(r['KiB'])==mem:
            result[r['call'],21]=int(r['mix_total'])
    for r in read(prefix+'io.csv'):
        if int(r['KiB'])==mem and r['kernel']=='mos':
            result[r['operation'],5]=int(r['median_us'])
    vals=samples(version,mem)
    for op,kind in [(3,'read'),(4,'write')]:
        for size in (128,512,4096,6144):
            times=[sum(vals[t,op,i] for i in range(size//128)) for t in (1,2,3)]
            result[kind+str(size),3]=statistics.median(times)
    return result
with (root/'comparaison.csv').open('w') as f:
    out=csv.writer(f)
    out.writerow('KiB appel repetitions WIP6_us WIP7_us delta_us variation_pct'.split())
    for mem in (128,2048):
        old,new=[collect(v,mem) for v in ('stage6','stage7')]
        assert old.keys()==new.keys()
        for key,a in old.items():
            b=new[key]
            out.writerow([mem,*key,a,b,b-a,round(100*(b-a)/a,2)])
