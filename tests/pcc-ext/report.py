"""Generate the comparison from logged guest runs, with no cycle estimates."""
import argparse
import re
from pathlib import Path

parser=argparse.ArgumentParser()
parser.add_argument('logs',type=Path,help='directory containing baseline and current test output')
args=parser.parse_args()
root=args.logs
banks=(1,3,7,15,31,63)

def symbols(version,n):
    log=(root/f'{version}-{n}').read_text()
    assert 'FSCK OK' in log and log.count('NAMES OK')==4
    return {int(count):int(cycles) for count,cycles in
            re.findall(r'CYCLES \d+ (\d+) (\d+)',log)}

def measured(n,case):
    path=root/'ref2710'/str(n) if case=='baseline' else root/'fin2710'/f'{n}-{case}'
    text=path.read_text()
    assert 'PASS ' in text,path
    return tuple(map(int,re.search(r'CYCLES (\d+) (\d+)',text).groups()))

print("""# Native PCC extended declarations and frames, 0.27.10

## How to read the measurements

Apple2js executes the guest compiler, assembler, linker and test binaries
on an emulated 65C02. Counts include shell dispatch and console I/O.
Full memory copies are enabled. Total memory includes the main 64 KiB.
At 1 MHz a million cycles equals one second of CPU time. These single
runs cannot predict physical disk latency or small changes due to timer
phase. An increase in the cycle count means a slower command.

### Same source compiled by both releases

Each disk boots once for the sequence of 16, 32, 64 and 1,024 globals.
Only the cc command is timed. The compiled programs must print NAMES OK.
The last column is the change for 1,024 globals.

| KiB | 32 old | 32 new | 1,024 old | 1,024 new | Change |
|---:|---:|---:|---:|---:|---:|""")
for n in banks:
    a=symbols('results279',n)
    b=symbols('timing2710',n)
    print(f'| {(n+1)*64} | {a[32]:,} | {b[32]:,} | {a[1024]:,} | {b[1024]:,} | {(b[1024]/a[1024]-1)*100:+.2f}% |')

print("""
### Small recursive program

The same K&R source with a 32-byte local array is compiled and executed
on fresh disks. The old and new binaries both use the hardware stack.

| KiB | Build old | Build new | Run old | Run new |
|---:|---:|---:|---:|---:|""")
for n in banks:
    values=measured(n,'baseline')+measured(n,'small')
    print(f'| {(n+1)*64} | {values[0]:,} | {values[2]:,} | {values[1]:,} | {values[3]:,} |')

print("""
### Extended workloads

The old compiler cannot represent these workloads. There is no
successful 0.27.9 cycle count for comparison. Each cell below shows
build cycles followed by execution cycles on 0.27.10.

| KiB | 512 typedefs | 512 enum values | 128 tags, 1,024 fields | Recursive 2,032-byte frame | 8 KiB frame |
|---:|---:|---:|---:|---:|---:|""")
for n in banks:
    cells=[]
    for case in ('aliases','constants','records','stack','frame8'):
        build,run=measured(n,case)
        cells.append(f'{build:,} / {run:,}')
    print('|',64*(n+1),'|',' | '.join(cells),'|')
