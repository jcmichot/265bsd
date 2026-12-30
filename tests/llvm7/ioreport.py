"""Comparer le coût utilisateur et les entrées dans _swap. Les intervalles
fork parent et exec enfant se recouvrent, ils ne doivent pas être sommés."""
from pathlib import Path
from statistics import median
import csv
expected={'create':3,'write64':64,'closeW':0,'stat':0,'open':3,'read64':64,
          'closeR':0,'unlink':0,'forkChild':0,'exec':None,'fork':None,'wait':None}
with open('w/io.csv','w') as f:
    out=csv.writer(f)
    out.writerow('KiB kernel operation samples median_us min_us max_us median_swap_entries'.split())
    for b in (1,31):
        for v in ('cc','stage2','mos'):
            log=Path(f'w/io-{v}-{b}.log')
            if v=='stage2' and not log.exists():continue
            lines=log.read_text().splitlines()
            assert lines.count('run iobench => IOPASS')==5
            values={op:[] for op in expected}
            for line in lines:
                if not line.startswith('IO '):continue
                _,trial,op,cycles,a,swaps=line.split()
                if expected[op] is not None:assert int(a)==expected[op]
                if op in ('fork','wait'):assert 1<int(a)<255
                values[op].append((int(cycles),int(swaps)))
            for op,pairs in values.items():
                assert len(pairs)==5
                t,n=zip(*pairs)
                out.writerow([64*(1+b),v,op,len(t),median(t),min(t),max(t),median(n)])
