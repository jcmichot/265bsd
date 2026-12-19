"""Disjoint startup cycle buckets for the 0.24.2 and 0.24.3 Hack traces.

Classify opcode fetches, never data addresses. Overlay addresses shared
by several routines are reported as ranges rather than guessed symbols.
"""
from collections import Counter
from bisect import bisect_right
import csv
import gzip
from pathlib import Path


def classify(mapping, pc, symbols, labels):
    if 0x9b00 <= pc < 0x9d00:
        return 'prior: MP1 gate'
    if mapping == 'main':
        if 0xd040 <= pc < 0xd080 or 0xd0e0 <= pc < 0xd100:
            return 'prior: kernel copy loops'
        if 0x9800 <= pc < 0x9b00:
            return 'prior: main bridge'
        if symbols['_memcpy'] <= pc < symbols['_memmove']:
            return 'kernel memcpy and argument setup'
        if symbols['tosadda0'] <= pc < symbols['__BSS_RUN__']:
            # Attribute shared tails to the nearest preceding linker label.
            name = labels[bisect_right(labels, (pc, '~')) - 1][1]
            if name.startswith(('push', 'pop')):
                return 'cc65 push/pop'
            if name.startswith(('incsp', 'decsp', 'addysp', 'subysp')):
                return 'cc65 stack adjustment'
            if name.startswith(('ld', 'st', 'lea')) and name.endswith('sp'):
                return 'cc65 stack access'
            if any(op in name for op in ('mul', 'div', 'mod')):
                return 'cc65 multiply/divide/remainder'
            return 'other kernel cc65 helpers'
        # In 0242 the C routine ends at RTS at $19ea. In 0243 it precedes plot.
        end = 0x19eb if symbols['_clearVideo'] == 0x19af else symbols['_plot']
        if symbols['_clearVideo'] <= pc < end:
            return 'Apple80 clearVideo'
        if symbols['_plot'] <= pc < symbols['_scroll']:
            return 'Apple80 plot'
        if symbols['_run'] <= pc < symbols['_moveblock'] or 0x6b00 <= pc < 0x6f00:
            return 'run and GUARD'
        if 0xc700 <= pc < 0xc800:
            return 'slot 7 ROM'
        if 0x8000 <= pc < 0x9000:
            return 'main 8000-8fff including launcher'
        if 0xa000 <= pc < 0xc000:
            return 'main a000-bfff overlays'
        return 'other main fetches'
    if 0x9800 <= pc < 0x9b00:
        return 'auxiliary bridge'
    if mapping == 'aux63':
        if 0x200 <= pc < 0x117d:
            return 'resident libc FAST'
        if 0x117d <= pc < 0x2b96 or 0xa000 <= pc < 0xa599:
            return 'resident game HOT and HOT2'
        return 'other process bank code'
    return 'other RAMWorks bank code'


def count(version):
    path = Path(__file__).parent/'hack-profiles'
    symbols = {}
    for line in (path/(version+'.lbl')).read_text().splitlines():
        _,address,name = line.split()
        symbols[name.lstrip('.')]=int(address,16)
    labels = sorted((addr, name) for name, addr in symbols.items())
    result=Counter()
    with gzip.open(path/(version+'.tsv.gz'),'rt') as stream:
        for row in csv.DictReader(stream,delimiter='\t'):
            if row['phase']=='2':
                result[classify(row['map'],int(row['pc'],16),symbols,labels)]+=int(row['cycles'])
    result['remaining subtotal']=sum(v for k,v in result.items() if not k.startswith('prior:'))
    return result


old,new=map(count,('0242','0243'))
for name in sorted(set(old)|set(new)):
    print(f'{name:38} {old[name]:10} {new[name]:10}')
