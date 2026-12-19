"""Count direct gate cycles, byte multiplication and resident transfers.

These PC ranges are specific to the two Hack link maps. Entry counts
include tail jumps and are not counts of physical RAMWorks writes.
"""
from collections import Counter
import csv
import gzip
from pathlib import Path


def counters(version, suffix):
    path = Path(__file__).parent / 'hack-profiles' / (version + suffix + '.tsv.gz')
    # The byte multiplier ends just before memmove in FAST.
    end = {'0245': 0x0cb3, '0246': 0x0cea, '0247': 0x0cea, '0248': 0x0cea, '0249': 0x0cea}[version]
    totals = [Counter() for _ in range(6)]
    with gzip.open(path, 'rt') as stream:
        for record in csv.DictReader(stream, delimiter='\t'):
            phase = int(record['phase'])
            if phase not in (2,4,5,6,7,8):
                continue
            row = totals[0 if phase == 2 else phase-3]
            pc = int(record['pc'],16)
            cycles = int(record['cycles'])
            # Include the register restore moved to the Hack bridge tail.
            if 0x9b00 <= pc < 0x9d00 or (version == '0249' and 0x9af4 <= pc < 0x9aff):
                row['gate'] += cycles
            if record['map'] != 'aux63':
                continue
            if 0xc79 <= pc < end:
                row['mul'] += cycles
            if pc in (0x8069, 0x807b):
                row['calls'] += int(record['hits'])
    return totals


if __name__ == '__main__':
    print('| Interval | Gate cycles | Byte multiply cycles | MP1 calls and jumps |')
    print('|---|---:|---:|---:|')
    for suffix in ('', '-actions'):
        old, new = (counters(v, suffix) for v in ('0248', '0249'))
        if not suffix:
            for rows in (old,new):
                rows[1:] = [sum(rows[1:],Counter())]
            labels = ['Startup', 'Five waits']
        else:
            labels = ['Startup', 'Hit 1', 'Hit 2', 'Down', 'Up', 'Wait after return']
        for label, a, b in zip(labels, old, new):
            if suffix and label == 'Startup':
                continue
            values = [f'{a[k]:,} / {b[k]:,}' for k in ('gate','mul','calls')]
            print('| ' + ' | '.join([label]+values) + ' |')
