"""Contrôler les retours, puis séparer cycles du service et durée totale."""
from pathlib import Path
import csv,statistics
names={20:'getpid',24:'getuid',47:'getgid',64:'maxproc',66:'getppid',36:'sync',6:'close(-1)'}
with open('w/raw.csv','w') as f,open('w/median.csv','w') as g:
    raw=csv.writer(f)
    summary=csv.writer(g)
    raw.writerow('KiB kernel index BRK cycles_total cycles_service A'.split())
    summary.writerow('KiB call cc_total mix_total cc_service mix_service speedup_total'.split())
    for banks in (1,31):
        mem=64*(1+banks)
        rows={}
        for variant in ('cc','mos'):
            log=Path(f'w/{variant}{banks}.log').read_text()
            assert 'run proctest => OK' in log
            rows[variant]=[list(map(int,l.split()[1:])) for l in log.splitlines() if l.startswith('BRK ')]
            assert len(rows[variant])==147
            for r in rows[variant]:
                raw.writerow([mem,variant]+r)
        for a,b in zip(rows['cc'],rows['mos']):
            assert a[:2]==b[:2] and a[4]==b[4]
        for op,name in names.items():
            vals=[statistics.median(r[i] for r in rows[k] if r[1]==op) for i in [2,3] for k in ('cc','mos')]
            line=[mem,name,*vals,round(vals[0]/vals[1],2)]
            print(*line)
            summary.writerow(line)
