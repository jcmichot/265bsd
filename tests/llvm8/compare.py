"""Compare two independent runs of the original WIP7 harness."""
import csv
import sys
from pathlib import Path

def measurements(folder):
    # The legacy collector calls its current column WIP7 in both runs.
    path = Path(folder) / 'kernel-src/w/comparaison.csv'
    with path.open() as stream:
        return {(r['KiB'], r['appel'], r['repetitions']): int(r['WIP7_us'])
                for r in csv.DictReader(stream)}

old, new = map(measurements, sys.argv[1:])
assert old.keys() == new.keys() and len(old) == 54
writer = csv.writer(sys.stdout)
writer.writerow('KiB appel repetitions WIP7_us WIP8_us delta_us variation_pct'.split())
for key, elapsed in old.items():
    delta = new[key] - elapsed
    writer.writerow([*key, elapsed, new[key], delta, round(100*delta/elapsed, 2)])
