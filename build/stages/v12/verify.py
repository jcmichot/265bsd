"""Audit the evidence supplied with the WIP, without invoking the emulator."""
import csv
import hashlib
import json
from pathlib import Path
import subprocess
import sys

root = Path('v12')
logs = root / 'log'
image = root / 'V7-02739-WIP12.po'
digest = hashlib.sha256(image.read_bytes()).hexdigest()
subprocess.run([sys.executable, root / 'report.py'], check=True)

# Compare the raw guest counters to the exported per-boot CSVs. The last
# operation is a read-only check, outside the transfer's timed interval.
for banks in (1, 31):
    for case in ('std','put','cs','locw','loccs','window','cswindow','double','overwrite','lan','lanwindow','lanlocal'):
        stem = logs / f'final-{banks}-{case}'
        lines = stem.with_suffix('.log').read_text().splitlines()
        assert lines[0] == 'Disk SHA256 ' + digest, stem
        records = [json.loads(line[7:]) for line in lines if line.startswith('RESULT ')]
        assert records[-1]['cmd'] == 'fsck' and records[-1]['expect'] == 'FSCK OK'
        with stem.with_suffix('.csv').open() as source:
            rows = list(csv.DictReader(source))
        assert len(rows) == len(records), stem
        for row, event in zip(rows,records):
            assert row['cmd'] == event['cmd'] and int(row['cycles']) == event['cycles']
            assert json.loads(row['counts']) == event['counts']
    for card in ('window','cswindow','lanwindow'):
        stem=logs/f'final-{banks}-{card}'
        with stem.with_suffix('.csv').open() as source:
            jobs={r['proto']:json.loads(r['counts']) for r in csv.DictReader(source)}
        calls=jobs['nfs-long']
        assert calls.get('UDP20048',calls.get('MOUNT'))==1
        if card=='window':
            assert jobs['smb-long']['SMB0']==1
        assert stem.with_suffix('.log').read_text().count('AUX stores during prefetch 120')==(2 if banks==31 else 0)

for stem,size in [('extra-1-lan',4103),('extra-1-oddcs',4103),
                  ('validatedloss-1-lan',32768),('validatedloss-1-cs',32768)]:
    data=(logs/(stem+'.log')).read_text()
    assert digest in data and '"expect":"FSCK OK"' in data
    assert sum(line.startswith('VERIFIED ') and f' {size} ' in line for line in data.splitlines())==6
    if 'loss' in stem:
        for key in ('lostSyn','lostRequest','future','badChecksum'):
            assert f'"{key}":1' in data
for mark,banks,size in [('at',31,126976),('after',31,126977),('three',31,196615),
                        ('small',1,74240),('over',1,74241)]:
    data=(logs/f'edge-{mark}-{banks}-band.log').read_text()
    assert digest in data
    for target in ('big1','big2'):
        assert f'VERIFIED {target} {size} ' in data
print('OK: 24 main boots, 4 transfer controls and 10 boundary copies')

# These control boots do not participate in the reported throughputs.
assert 'AUX bulk sectors 120' in (logs/'final-31-window.log').read_text()
for card in ('cs','lan'):
    data=(logs/f'corrupt-{card}.log').read_text()
    assert digest in data and '"expect":"FSCK OK"' in data
    assert '"badNFS":1' in data and '"badSMB":1' in data
    assert data.count('VERIFIED ')==2
original=Path('v11/V7-02739-WIP11.po').read_bytes()
for feature,banks,start,end in [('reserve',1,0x564b,0x5694),('cache',31,0x4b68,0x4b76)]:
    disk=bytearray(image.read_bytes())
    base=1026*512-4096
    disk[base+start:base+end]=original[base+start:base+end]
    data=(logs/f'control-{feature}-{banks}.log').read_text()
    assert hashlib.sha256(disk).hexdigest() in data
    assert data.count('VERIFIED ')==5 and '"expect":"FSCK OK"' in data
print('OK: 120 AUX sectors stored in bands, 4 damaged frames, 2 isolated controls')
