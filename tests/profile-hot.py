"""Generate GNU entry weights from the matching 64-bank profile and symbols."""
import argparse
import collections
import csv
import json
from pathlib import Path
import re

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('trace',type=Path)
parser.add_argument('symbols',type=Path)
args = parser.parse_args()
addresses = dict(re.findall(r'\b(G\d+)\s+([A-F0-9]{6}) RLA',
                            (args.symbols/'aux.map').read_text()))
names = {}
for unit,name,page,key in json.loads((args.symbols/'functions.json').read_text()):
    names[f'aux{43+page//22}',int(addresses[key],16)] = unit+' '+name

# Warm input and execution phases of the standard interactive session.
weights = collections.Counter()
with args.trace.open() as stream:
    for row in csv.DictReader(stream,delimiter='\t'):
        key = names.get((row['map'],int(row['pc'],16)))
        if key and int(row['phase']) in (7,8,9,10):
            weights[key] += int(row['hits'])
if not weights:
    parser.error('No matching function entries')
print(json.dumps(dict(weights.most_common()),indent=2))
