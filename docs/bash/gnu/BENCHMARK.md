# GNU Bash 2.05b and Readline performance on 265BSD 0.23.2

The same queued session ran on both distribution images in Apple2js,
with 64 RAMWorks banks, TIMER=2 and MB_SLOT=1. Each row gives emulated
CPU cycles. At 1 MHz one million cycles takes one second. Real hardware
and host disk delays were not timed.

| Operation | 0.23.1 | 0.23.2 | Reduction |
| --- | ---: | ---: | ---: |
| Interactive startup | 163,446,447 | 134,506,901 | 17.7% |
| First echo | 32,268,856 | 18,493,168 | 42.7% |
| Second echo | 8,268,880 | 6,005,971 | 27.4% |
| Third echo | 8,270,830 | 6,006,196 | 27.4% |
| Readline input for third echo | 4,352,490 | 3,215,459 | 26.1% |
| Third echo including input | 12,623,320 | 9,221,655 | 26.9% |
| echo GNU65 | 9,738,981 | 7,130,921 | 26.8% |
| exit | 6,758,071 | 6,602,665 | 2.3% |
| --version | 39,458,935 | 35,671,005 | 9.6% |
| -c echo GNU65 | 139,159,972 | 114,954,632 | 17.4% |

Interactive execution starts when Return is consumed and ends when the
next character is accepted. The preceding input interval includes line
editing and redisplay for four queued characters. No human typing delay
is included. The final two rows use gnu-bench.py and include command
submission and return to the parent, sampled every 2000 instructions.
The two interactive runs with and without profiling agree cycle for cycle
on the third echo. These are individual deterministic workloads.

## Where the cycles went

| Address group | 0.23.1 | 0.23.2 |
| --- | ---: | ---: |
| Startup, kernel cache and copy | 67,422,117 | 53,737,760 |
| Startup, GNU relay | 28,609,205 | 16,833,330 |
| Startup, GNU bridge | 7,388,648 | 6,783,030 |
| Input, GNU relay | 2,832,698 | 1,801,838 |
| Third echo, GNU relay | 5,501,070 | 3,481,573 |
| Third echo, kernel cache and copy | 784,455 | 698,020 |

The new packing order uses function entry hits collected in phases 7-10
of this same workload. Gains include the new gate, layout and kernel
changes together. This is a training workload, not an independent test of
other programs. The GNU image shrank from 960528 to 931856 bytes.
A warm echo still spent 58% of its cycles in the direct relay.

## Bank selection versus copying

A write to $C073 selects a bank for the entire mapped AUX region.
A 2 KiB page is the lazy disk loading unit. A cached call does not
copy 2 KiB. Switching banks also changes the data visible to the CPU.
The code and private state must remain consistent across that switch.

The kernel block loop at $D040 used 34181700 cycles for 4802 calls in
phase 2. At this rate a single 48 KiB transfer takes about 0.68 s at
1 MHz and 64 KiB takes 0.91 s. These are linear projections of RAM copy
cost only. They exclude V7 I/O, wrapper code, reverse copies and special
handling of the I/O hole and Language Card. The profiler checks 6345
block transfers and 7140 page transfers across the complete session.
The 28-bank lease is unchanged, with 407 generated code pages and
14 table and runtime pages occupying 20 banks in total.

## Reproduction

Run at repository root with the Apple2js dependency directory in $deps.
Use a fresh process for each invocation. See tests/PROFILING.md.

    for image in /path/to/265bsd-0231.po 265bsd-0232.po
    do
        python3 tests/gnu-interactive.py "$deps" "$image"
        python3 tests/gnu-bench.py "$deps" "$image"
        python3 tests/profile.py "$deps" "$image" '/bin/bash-2.05b -i' echo echo echo 'echo GNU65' exit --out "$image.tsv"
        python3 tests/profile-report.py "$image.tsv" --gnu --phase 2 --phase 7 --phase 8
    done
