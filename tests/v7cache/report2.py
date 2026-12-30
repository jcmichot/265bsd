"""Recompute 128 KiB medians from all three builds and layouts."""
import csv
import json
from pathlib import Path
from statistics import median

folder = Path(__file__).parent

def sample(name):
    # Fresh benchmark results take precedence over archived measurements.
    path = folder / name
    if path.exists():
        return path.read_text()
    return json.loads((folder / 'samples.json').read_text())[name]

builds = ('base', 'wip', 'wip2')
layouts = ('/tmp/sub', '/home', '/home+128')
metrics = ('ms', 'inodeAddress', 'readblk', 'reads', 'writes', 'cycles')
def summarize(samples):
    assert len(samples) == 3 and all(row[3] for row in samples)
    cycles = [row[2] for row in samples]
    io = [median(sum(op == kind for op, _ in row[7]) for row in samples)
          for kind in ('r', 'w')]
    return [median(cycles)/1000, median(row[4] for row in samples),
            median(row[5] for row in samples), *io, ' '.join(map(str,cycles))]

with (folder/'cache-report.csv').open('w', newline='') as stream:
    writer = csv.writer(stream)
    writer.writerow(['directory','operation','gain_vs_base_pct','gain_vs_wip1_pct'] +
                    [build+'_'+field for build in ('base','wip1','wip2') for field in metrics])
    for layout, directory in enumerate(layouts):
        data = [json.loads(sample(f'{build}-{layout}.json')) for build in builds]
        for i, operation in enumerate(('create','link','unlink_shared','unlink_last')):
            values = [summarize(rows[i::4]) for rows in data]
            gains = [round(100*(1-values[2][0]/v[0]),2) for v in values[:2]]
            writer.writerow([directory, operation,*gains,*sum(values,[])])
