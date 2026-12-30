"""Verify all eight loads in the common 0.27.3 kernel copy loop."""
from collections import Counter
import csv
import sys

hits = Counter()
with open(sys.argv[1]) as stream:
    for row in csv.DictReader(stream, delimiter='\t'):
        if row["map"] == "main" and 2 <= int(row["phase"]) <= 8:
            hits[int(row['pc'], 16)] += int(row['hits'])

# Both wrappers enter the same unrolled loop. Service-cache transfers
# advance a single page, while the general moveblock routine advances two.
blocks, pages = hits[0xd040], hits[0xd0e0]
assert blocks and pages, 'Exercise both copy paths before checking a trace'
total = blocks * 512 + pages * 256
for i in range(8):
    actual = hits[0xd047 + 5*i] * 8
    assert actual == total, (i, total, actual)
print(f'{blocks} blocks + {pages} pages = {total} bytes OK')
