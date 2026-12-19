"""Summarize opcode traces captured by tests/profile.py in Hack mode."""
import collections
import gzip
import csv
from pathlib import Path
import sys


def summarize(path):
    phases = collections.defaultdict(collections.Counter)
    reader = gzip.open if path.suffix == '.gz' else open
    with reader(path, 'rt') as stream:
        for row in csv.DictReader(stream,delimiter='\t'):
            phase = int(row['phase'])
            if phase not in (2,4,5,6,7,8):
                continue
            pc = int(row['pc'],16)
            mapping = row['map']
            if 0x9b00 <= pc < 0x9d00:
                group = 'MP1 gate'
            elif mapping == 'main' and (0xd040 <= pc < 0xd080 or 0xd0e0 <= pc < 0xd100):
                group = 'kernel copies'
            elif mapping == 'main' and 0x9800 <= pc < 0x9b00:
                group = 'main bridge'
            else:
                group = 'remaining'
            phases[phase][group] += int(row['cycles'])
    if sorted(phases) != [2,4,5,6,7,8]:
        raise ValueError(f'Incomplete Hack trace in {path}')
    return [phases[i] for i in sorted(phases)]


def table(before, after, actions=False):
    """Report each key interval separately. Only idle waits are averaged."""
    labels = (['First attack', 'Second attack', 'Descend', 'Ascend', 'Wait after return']
              if actions else [f'Wait {n}' for n in range(1, 6)])
    print('| Interval | Old cycles | New cycles | Reduction | Old gate | New gate |')
    print('|---|---:|---:|---:|---:|---:|')
    for label, old, new in zip(['Startup'] + labels, before, after):
        a, b = sum(old.values()), sum(new.values())
        print(f"| {label} | {a:,} | {b:,} | {100*(1-b/a):.2f}% | "
              f"{old['MP1 gate']:,} | {new['MP1 gate']:,} |")
    if not actions:
        for trace in (before, after):
            turns = sum(trace[1:], collections.Counter())
            print('Mean wait', sum(turns.values()) / 5, 'mean gate', turns['MP1 gate'] / 5)


if __name__ == '__main__':
    old, new = [summarize(Path(p)) for p in sys.argv[1:3]]
    table(old, new, '--actions' in sys.argv[3:])
