"""Compare Hack key intervals and check the captured game frames."""
from pathlib import Path
import sys


def load(path):
    frames, cycles, io = [], {}, {}
    for line in Path(path).read_text().splitlines():
        if line.startswith("phase "):
            _, phase, value = line.split()
            cycles[int(phase)] = int(value)
        elif line.startswith("io "):
            _, phase, reads, writes = line.split()
            io[int(phase)] = (int(reads), int(writes))
        elif not line.startswith("srand "):
            frames.append(line)
    return frames, cycles, io


def compare(first, second, actions):
    old, a, old_io = load(first)
    new, b, new_io = load(second)
    if old != new:
        raise ValueError("Console or game state differs at an input boundary")
    if actions:
        if sum("You hit the little dog" in s for s in old) != 2:
            raise ValueError("Both attacks must hit")
        levels = [s.split()[-1] for s in old if s.startswith('fixture ')]
        if levels[:5] != ['1', '1', '1', '2', '1']:
            raise ValueError("Unexpected level sequence")
    rows = (['First attack', 'Second attack', 'Down to level 2',
             'Back to level 1', 'Wait after return'] if actions else
            [f'Wait {i}' for i in range(1, 6)])
    print('| Interval | Old cycles | New cycles | Reduction | Reads old/new | Writes old/new |')
    print('|---|---:|---:|---:|---:|---:|')
    for phase, label in zip((2, 4, 5, 6, 7, 8), ['Startup'] + rows):
        r0, w0 = old_io[phase]
        r1, w1 = new_io[phase]
        print(f'| {label} | {a[phase]:,} | {b[phase]:,} | '
              f'{100*(1-b[phase]/a[phase]):.3f}% | {r0}/{r1} | {w0}/{w1} |')


if __name__ == '__main__':
    compare(sys.argv[1], sys.argv[2], '--actions' in sys.argv[3:])
