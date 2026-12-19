"""Summarize the cycle histogram without merging unrelated RAMWorks banks."""
import argparse
import bisect
import csv
import json
import re
from collections import Counter, defaultdict
from pathlib import Path

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('trace', type=Path)
parser.add_argument('--phase', type=int, action='append')
parser.add_argument('--top', type=int, default=10)
parser.add_argument('--mode', choices=['pc','page','region','symbol'],default='region')
parser.add_argument('--labels', type=Path, help='optional ld65 -Ln labels for main RAM')
parser.add_argument('--gnu', action='store_true',help='use 64-bank GNU guest layout')
parser.add_argument('--symbols',type=Path,default=Path(__file__).parent/'symbols')
args = parser.parse_args()
labels = defaultdict(dict)
if args.labels:
    for line in args.labels.read_text().splitlines():
        fields = line.split()
        if len(fields)==3 and fields[0]=='al' and not fields[2].startswith('.__'):
            labels['main'][int(fields[1],16)] = fields[2].lstrip('.')
if args.gnu and args.mode=='symbol':
    # On a fresh 64-bank boot page zero starts in bank 43.
    report=(args.symbols/'aux.map').read_text()
    addresses=dict(re.findall(r'\b(G\d+)\s+([A-F0-9]{6}) RLA',report))
    for unit,name,page,key in json.loads((args.symbols/'functions.json').read_text()):
        labels['aux'+str(43+page//22)][int(addresses[key],16)]=unit+':'+name
ordered = {bank:sorted(table) for bank,table in labels.items()}

def bucket(bank,pc):
    address=f'{bank} ${pc:04x}'
    if args.mode=='pc':
        return address
    if args.mode=='page':
        return address[:-2]+'xx'
    # The cache copier is relocated at boot and has no ordinary ld65 label.
    if bank=="main" and (0xd040<=pc<0xd080 or 0xd0e0<=pc<0xd100):
        return "kernel copy and cache"
    if args.mode=='symbol' and bank in ordered:
        keys=ordered[bank]
        i=bisect.bisect_right(keys,pc)-1
        if i>=0 and (bank=='main' or keys[i]//2048==pc//2048):
            return bank+' near '+labels[bank][keys[i]]
    if args.gnu:
        if bank!='main' and 0x9b00<=pc<0x9d00:
            return 'GNU direct relay'
        if 0x9800<=pc<0x9af0:
            return 'GNU bridge'
        if bank=='aux63':
            return 'GNU resident and runtime'
        if bank!='main' and 43<=int(bank[3:])<=62:
            return 'GNU generated code'
    if bank=='main':
        if 0x1000<=pc<0x6780:
            return 'kernel low'
        if 0xc000<=pc<0xd000:
            return 'slot and firmware'
    return address[:-2]+'xx'

phases=defaultdict(Counter)
with args.trace.open() as stream:
    for row in csv.DictReader(stream,delimiter='\t'):
        phase=int(row['phase'])
        if not args.phase or phase in args.phase:
            key=bucket(row['map'],int(row['pc'],16))
            phases[phase][key]+=int(row['cycles'])
if not phases:
    parser.error('No matching phase')
for phase,counts in phases.items():
    total=sum(counts.values())
    print(f'Phase {phase}: {total:,} cycles')
    for key,count in counts.most_common(args.top):
        print(f'{count:12,} {100*count/total:6.2f}%  {key}')
