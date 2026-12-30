"""Median kernel cycles and actual SmartPort calls on the two disk layouts."""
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

with (folder/'cache-report.csv').open('w', newline='') as stream:
    writer = csv.writer(stream)
    writer.writerow(['directory','operation','base_ms','wip_ms','gain_percent',
                     'base_reads','wip_reads','base_writes','wip_writes',
                     'base_inode_calls','wip_inode_calls','base_cycles','wip_cycles'])
    for layout, directory in enumerate(['/tmp/sub','/home']):
        data = [json.loads(sample(f'{build}-{layout}.json'))
                for build in ['base','wip']]
        for i, operation in enumerate(['create','link','unlink_shared','unlink_last']):
            samples = [rows[i::4] for rows in data]
            cycles = [[r[2] for r in run] for run in samples]
            before, after = map(median,cycles)
            counts = [median(sum(op==kind for op,block in r[7]) for r in run)
                      for kind in ['r','w'] for run in samples]
            inodes = [median(r[4] for r in run) for run in samples]
            writer.writerow([directory, operation, before/1000, after/1000,
                             round(100*(1-after/before),2),*counts,*inodes,
                             *[' '.join(map(str,c)) for c in cycles]])
