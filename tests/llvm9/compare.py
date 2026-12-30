"""Combine complete syscall medians and isolated kernel measurements."""
import csv
from pathlib import Path
from statistics import median

def collect(folder):
    values = {}
    with (folder/'comparaison.csv').open() as stream:
        for row in csv.DictReader(stream):
            # The historical harness always calls the measured column WIP7.
            key = row['KiB'], row['appel'], row['repetitions']
            values[key] = int(row['WIP7_us'])
    for banks in (1, 31):
        lines = (folder/f'fd{banks}.log').read_text().splitlines()
        assert 'run proctest => OK' in lines
        for op, name in [('3','read'), ('4','write'), ('19','seek')]:
            times = [int(r[3]) for r in map(str.split,lines)
                     if r and r[0]=='FD' and r[2]==op]
            assert len(times)==21
            values[str((banks+1)*64),name+'(-1)','21'] = median(times)
    assert len(values)==60
    return values

root = Path(__file__).parent
before, after = [collect(root/name) for name in ('stage8','stage9')]
assert before.keys()==after.keys()
with (root/'Benchmark-Kernel-WIP9.csv').open('w') as stream:
    writer = csv.writer(stream)
    writer.writerow('KiB appel repetitions WIP8_us WIP9_us delta_us variation_pct'.split())
    for key, old in before.items():
        new = after[key]
        writer.writerow([*key,old,new,new-old,round(100*(new-old)/old,2)])
