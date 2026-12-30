"""Validate sizes, console replies, copied data and SmartPort counters."""
import csv
from pathlib import Path
from statistics import median

root=Path(__file__).parent
def read(profile,b,k):
    log=(root/f'{profile}-{b}-{k}.log').read_text().splitlines()
    assert log[-1].startswith(f'FILE dup {1024*k} '),log[-1]
    measured={}
    for line in log:
        if line.startswith('MEASURE '):
            _,name,t,reply=line.split(' ',3)
            measured[name]=(int(t),reply)
    assert len(measured)==(3 if profile=='cc' else 9)
    return measured,log[-1]
with (root/'Utilitaires-LLVM-WIP12.csv').open('w') as stream:
    writer=csv.writer(stream)
    writer.writerow('RAM_KiB fichier_KiB commande WIP11_us WIP12_us gain_pct WIP12_cc65_us'.split())
    for b in (1,31):
        for k in (4,16,64):
            old,new,cc=[read(p,b,k) for p in ('old','new','cc')]
            assert old[1]==new[1]==cc[1]
            for name,(prev,output) in old[0].items():
                current,reply=new[0][name]
                assert reply==output,(name,reply,output)
                if name in cc[0]:
                    assert cc[0][name][1]==output
                writer.writerow([(b+1)*64,k,name,prev,current,round(100*(1-current/prev),2),cc[0].get(name,('',))[0]])
with (root/'Reecritures-V7-WIP12.csv').open('w') as stream:
    writer=csv.writer(stream)
    writer.writerow('KiB essai WIP11_secteurs WIP12_secteurs WIP11_us WIP12_us'.split())
    for b in (1,31):
        vals=[]
        for v in (11,12):
            lines=(root/f'stage{v}/rewrite{b}.log').read_text().splitlines()
            assert lines.count('run bulk4test => BULKPASS')==3
            vals.append({(int(t),int(i)):(int(w),int(dt)) for _,t,op,i,dt,w in
                (x.split() for x in lines if x.startswith('BLOCK ')) if op=='4' and int(i)>0})
        for trial in (1,2,3):
            writer.writerow([(b+1)*64,trial,*[sum(d[trial,i][j] for i in range(1,17)) for j in (0,1) for d in vals]])
