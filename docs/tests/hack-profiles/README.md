# Hack 1.0.3 cycle comparison

Apple2js 65C02, 64 RAMWorks banks, fresh V7 images, no saved game.
The startup interval starts when the keyboard acknowledges Return after
`hack -K` and ends at the first in-game key. Five period commands advance
five turns without moving. Each interval ends when the next key is consumed.
Quit, score display, boot and typing the shell command are excluded.

The baseline seed passed to srand was 6813. The second image reaches srand
earlier, so the profiler sets the A/X argument to 6813 at that entry only.
This changes no instructions or disk bytes. The release uses its regular
clock seed. Both runs produced the same console frames at the key boundaries.

| Interval | 0.24.0 cycles | 0.24.1 cycles |
|---|---:|---:|
| Startup | 220567509 | 75681060 |
| Wait 1 | 8968214 | 1678926 |
| Wait 2 | 8220262 | 1561403 |
| Wait 3 | 8485979 | 1666445 |
| Wait 4 | 8222184 | 1532931 |
| Wait 5 | 7777241 | 1330005 |
| Mean wait | 8334776 | 1553942 |

## Where cycles went

| Opcode fetch range | Old startup | New startup | Old five turns | New five turns |
|---|---:|---:|---:|---:|
| MP1 gate $9B00-$9CFF | 39217439 | 16291487 | 13850919 | 3933657 |
| Kernel copies $D040-$D07F and $D0E0-$D0FF | 36213822 | 21567662 | 267955 | 0 |
| Main bridge $9800-$9AFF | 32896606 | 2451817 | 3380700 | 310541 |
| All other addresses | 112239642 | 35370094 | 24174306 | 3525512 |

These are exclusive PC counts, not inclusive function costs. Before tuning,
five waits entered curs 317 times and write 310 times. The port now batches
rows, uses memset for level initialization, groups frequently used MP1
pages and links selected arithmetic, formatting and game routines directly
in the process bank. Indirect calls retain their MP1 entry points.
The remaining kernel copies alone take about 21.6 million startup cycles.
Different levels, combat, inventory, saves and physical I/O can cost more.

## Reproduction from the project root

Use the addresses below only with the supplied binaries. For another link,
look up _srand in the corresponding aux.map. The Hack cross-build writes
that map and functions.json alongside the bin directory.

```sh
HACK_PROFILE=1 HACK_SRAND=0x8d76 python3 tests/profile.py "$deps" 265bsd-0240.po --out old.tsv
HACK_PROFILE=1 HACK_SRAND=0x8c7e HACK_SEED=6813 python3 tests/profile.py "$deps" 265bsd-0241.po --out new.tsv
python3 tests/hack-report.py old.tsv new.tsv
```

Alternatively use gzip -dc on the two bundled traces. The report uses phase
2 for startup and phases 4 through 8 for waits. The keyboard phase counter
also tracks shell line boundaries, so phase 3 is skipped.
