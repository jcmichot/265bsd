"""Compare complete console responses and summarize paired cycle counts."""
import json
from pathlib import Path
from statistics import median

def rows(version, mode, banks):
    path = Path('tests/results/commands-02724') / f'{version}-{mode}-{banks}.log'
    records = [json.loads(line) for line in path.read_text().splitlines() if line.startswith('[')]
    assert len(records) == 24 and records[-1][2].startswith('FSCK OK'), path
    return records

for banks in (1, 7, 31):
    for mode in ('bench', 'irq'):
        old, new = [rows(v, mode, banks) for v in (23, 24)]
        for a,b in zip(old,new):
            assert (a[0],a[2]) == (b[0],b[2]), (a,b)
        if mode == 'bench':
            for i in range(4):
                times = [median(row[col] for row in samples[i:12:4])
                         for col in (3,1) for samples in (old,new)]
                print((banks+1)*64,old[i][0],*times)
