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
before, after = [collect(root/name) for name in ('stage10','stage11')]
assert before.keys()==after.keys()
with (root/'Benchmark-Kernel-WIP11.csv').open('w') as stream:
    writer = csv.writer(stream)
    writer.writerow('KiB appel repetitions WIP10_us WIP11_us delta_us variation_pct'.split())
    for key, old in before.items():
        new = after[key]
        writer.writerow([*key,old,new,new-old,round(100*(new-old)/old,2)])

# Count submitted SmartPort sectors during write calls only.
def writes(folder,banks):
    lines=(folder/f'count{banks}.log').read_text().splitlines()
    assert lines.count('run bulk4test => BULKPASS')==3
    return {(int(t),int(i)):int(n) for flag,t,op,i,dt,n in
            (row.split() for row in lines if row.startswith('BLOCK ')) if op=='4'}

with (root/'Ecritures-V7-WIP11.csv').open('w') as stream:
    writer=csv.writer(stream)
    writer.writerow('KiB octets essai secteurs_WIP10 secteurs_WIP11'.split())
    for b in (1,31):
        data=[writes(root/n,b) for n in ('stage10','stage11')]
        for size in (128,512,4096,6144):
            for trial in (1,2,3):
                writer.writerow([(b+1)*64,size,trial,*[sum(d[trial,i] for i in range(size//128)) for d in data]])
