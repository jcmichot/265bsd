"""Audit captured transfers against the actual 0.27.40 disk."""
from pathlib import Path
import csv
import hashlib
import json

root = Path('tests/release40')
digest = hashlib.sha256(Path('265bsd-02740.po').read_bytes()).hexdigest()
rows = []
for bank in (1,31):
    for case in 'std put cs lan window cswindow lanwindow locw loccs lanlocal double overwrite'.split():
        stem = root/'log'/f'{bank}-{case}'
        lines = stem.with_suffix('.log').read_text().splitlines()
        assert lines[0] == 'Disk SHA256 '+digest, stem
        for match in ['uname -v => 2.65BSD 0.27.40','kern.osrelease: 0.27.40',
                      f'mem => {bank} AUX BANKS', '"cmd":"fsck","expect":"FSCK OK"']:
            assert any(match in s for s in lines), (stem,match)
        records=[json.loads(line[7:]) for line in lines if line.startswith('RESULT ')]
        with stem.with_suffix('.csv').open() as source:
            jobs=list(csv.DictReader(source))
        assert len(records)==len(jobs)
        assert sum(line.startswith('VERIFIED ') for line in lines)==sum(bool(j['proto']) for j in jobs)>0
        card = 'W5100'
        if case in ('cs','cswindow','loccs'):
            card='CS8900A'
        if case.startswith('lan'):
            card='LANceGS'
        if case in ('double','overwrite'):
            card='V7'
        for event,job in zip(records,jobs):
            assert job['cmd']==event['cmd'] and int(job['cycles'])==event['cycles']
            if not job['proto'] or case=='overwrite':
                continue
            assert abs(float(job['KiBps_1MHz'])-int(job['size'])*1e6/1024/event['cycles'])<0.000051
            rows.append(dict(KiB=(1+bank)*64,card=card,scenario=case,**job))
assert len(rows)==104
with (root/'NET-02740.csv').open('w',newline='') as f:
    writer=csv.DictWriter(f, fieldnames=rows[0].keys())
    writer.writeheader()
    writer.writerows(rows)
print('PASS',digest,'24 boots with fsck, 104 timings, 4 overwrite controls')
