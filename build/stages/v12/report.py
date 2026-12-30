"""Pair only completed, byte-verified jobs from the two immutable disks."""
from pathlib import Path
import csv,hashlib
root=Path('v12')
hashes={}
for row in (root/'SHA256.txt').read_text().splitlines():
    digest,name=row.split()
    assert hashlib.sha256(Path(name).read_bytes()).hexdigest()==digest
    hashes[int(name.split('/')[0][1:])]=digest

def verified(version,banks,scenario):
    prefix='final'
    path=Path(f'v{version}')/'log'/f'{prefix}-{banks}-{scenario}'
    log=path.with_suffix('.log').read_text()
    assert hashes[version] in log and '"cmd":"fsck","expect":"FSCK OK"' in log,path
    with path.with_suffix('.csv').open() as f:
        rows=[r for r in csv.DictReader(f) if r['proto']]
    assert len(rows)==log.count('VERIFIED ')>0,path
    for r in rows:
        measured=1e6*int(r['size'])/1024/int(r['cycles'])
        assert abs(float(r['KiBps_1MHz'])-measured)<0.000051
    return {r['proto']:r for r in rows}

def series(banks,scenario,card,reference=True):
    old=verified(11,banks,scenario) if reference else {}
    new=verified(12,banks,scenario)
    assert old.keys()<=new.keys()
    for test,current in new.items():
        prev=old.get(test)
        if prev:
            assert all(prev[k]==current[k] for k in ('size','cmd'))
        row=dict(KiB=64*(banks+1),card=card,scenario=scenario,test=test,
                 bytes=current['size'],WIP11=prev['KiBps_1MHz'] if prev else '',
                 WIP12=current['KiBps_1MHz'],
                 gain_pct=round(100*(int(prev['cycles'])/int(current['cycles'])-1),2) if prev else '',
                 cmd=current['cmd'])
        for key in ('cycles','v7','network','calls','reads','writes','superWrites','commits','counts'):
            for version,source in ((11,prev),(12,current)):
                value=source[key] if source else ''
                if key=='network' and value=='0':
                    value='' # No W5100 primitives in the CS or local runs.
                if key=='superWrites' and source and not value:
                    value=0
                row[f'{key}_WIP{version}']=value
        yield row

rows=[]
for n in (1,31):
    for case in ('std','put','window','locw'):
        rows.extend(series(n,case,'W5100'))
    rows.extend(series(n,'loccs','CS8900A'))
    rows.extend(series(n,'cs','CS8900A'))
    rows.extend(series(n,'cswindow','CS8900A'))
    for case in ('lan','lanwindow','lanlocal'):
        rows.extend(series(n,case,'LANceGS'))
    rows.extend(series(n,'double','local'))
    for version in (11,12):
        assert len(verified(version,n,'overwrite'))==2

assert len(rows)==104
with (root/'V7-02739-WIP12.csv').open('w',newline='') as f:
    writer=csv.DictWriter(f, fieldnames=rows[0].keys())
    writer.writeheader()
    writer.writerows(rows)
print(len(rows),'WIP12 cases,',sum(bool(r['WIP11']) for r in rows),'paired results')

# Markdown companion. Preserve full precision in the CSV.
lines = ['# Débits à 1 MHz en Kio/s', '',
         'Un passage par commande. Les écarts sont calculés avant arrondi. '
         'Une case vide indique une opération sans référence WIP11.', '']
for memory in (128,2048):
    lines += [f'## {memory} Kio', '',
              '| Carte | Série | Test | Octets | WIP11 | WIP12 | Gain |',
              '|---|---|---|---:|---:|---:|---:|']
    for row in rows:
        if row['KiB'] != memory:
            continue
        old = row['WIP11']
        gain = f"{row['gain_pct']:+.2f} %" if old else ''
        lines.append(f"| {row['card']} | {row['scenario']} | {row['test']} | "
                     f"{row['bytes']} | {old} | {row['WIP12']} | {gain} |")
    lines.append('')
(root/'Comparatif.md').write_text('\n'.join(lines))
