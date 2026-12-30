"""Recompute 128 KiB medians from six builds and four layouts."""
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

builds = ('base', 'wip', 'wip2','wip3','wip4','wip5')
layouts = ('/tmp/sub', '/home', '/home+128','/home+128 burst')
metrics = ('ms', 'inodeAddress', 'readblk', 'reads', 'writes', 'cycles')
def summarize(samples, total):
    aggregate = sum if total else median
    assert samples and all(row[3] for row in samples)
    cycles = [row[2] for row in samples]
    io = [aggregate(sum(op == kind for op, _ in row[7]) for row in samples)
          for kind in ('r', 'w')]
    return [aggregate(cycles)/1000, aggregate(row[4] for row in samples),
            aggregate(row[5] for row in samples), *io, ' '.join(map(str,cycles))]

with (folder/'cache-report.csv').open('w', newline='') as stream:
    writer = csv.writer(stream)
    writer.writerow(['directory','operation','gain_vs_base_pct','gain_vs_wip1_pct','gain_vs_wip2_pct','gain_vs_wip3_pct','gain_vs_wip4_pct'] +
                    [build+'_'+field for build in ('base','wip1','wip2','wip3','wip4','wip5') for field in metrics])
    for layout, directory in enumerate(layouts):
        data = [json.loads(sample(f'{build}-{layout}.json')) for build in builds]
        if layout == 3:
            groups = [('first',slice(1)), ('next_11',slice(1,12)),
                      ('total_12',slice(12)), ('reuse_high',slice(12,13)),
                      ('reuse_low',slice(13,14))]
        else:
            groups = [(op,slice(i,None,4)) for i,op in enumerate(
                ('create','link','unlink_shared','unlink_last'))]
            groups.extend([('first',slice(1)),('next_2',slice(4,None,4))])
        assert all(len(rows)==(14 if layout==3 else 12) for rows in data)
        for operation, selection in groups:
            values = [summarize(rows[selection], operation=='total_12') for rows in data]
            gains = [round(100*(1-values[5][0]/v[0]),2) for v in values[:5]]
            writer.writerow([directory, operation,*gains,*sum(values,[])])

    # One open and one stat per round. The first lookup in open is
    # measured separately. Do not mix nested and inclusive intervals.
    data = [json.loads(sample(f'{build}-names.json')) for build in builds]
    for op in ('lookup', 'open', 'stat'):
        for index, suffix in [(slice(1), '_first'), (slice(1,None), '_warm')]:
            values=[]
            for rows in data:
                assert len(rows)==16
                calls=rows[1::2] if op=='stat' else rows[::2]
                cycles=[r['lookups'][0] if op=='lookup' else r['cycles'] for r in calls[index]]
                values.append([median(cycles)/1000,'','','','',' '.join(map(str,cycles))])
            gains=[round(100*(1-values[-1][0]/v[0]),2) for v in values[:-1]]
            writer.writerow(['/etc/motd',op+suffix,*gains,*sum(values,[])])
