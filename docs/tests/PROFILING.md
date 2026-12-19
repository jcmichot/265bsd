# 65C02 cycle profiling

Run from the repository root with Node, Python 3 and the Apple2js
dependencies used by tests/test-apple2js.cjs. The host records cycles
without changing the guest disk or installing a timer in the kernel.

    python3 tests/profile.py "$deps" 265bsd-025.po 'ls /bin' uptime --banks 1 --out system.tsv
    python3 tests/profile-report.py system.tsv --phase 2 --mode pc
    python3 tests/profile-report.py system.tsv --phase 4 --mode symbol --labels tests/symbols/kernel.lbl
    python3 tests/profile.py "$deps" 265bsd-025.po '/bin/bash-2.05b -i' echo echo echo 'echo GNU65' exit --out bash.tsv
    python3 tests/profile-report.py bash.tsv --gnu --phase 7 --phase 8 --top 15
    python3 tests/profile-report.py bash.tsv --gnu --phase 7 --mode symbol --top 50

Each argument is one console line. The final command must return to the
parent prompt. A trailing echo PROFILE_END closes the interval. Use
--banks 1 for 128 KiB or the default 64 for 4 MiB RAMWorks. Set PROFILE_DIR
when running sh rebuild.sh to export matching ld65 labels and GNU maps.

Phase 0 covers boot through the first key. Odd phases cover input from
the first consumed character through Return. Even phases cover processing
through the first consumed key of the next line. Ignore the final marker
phases. A command that reads stdin can consume queued keys. Inspect the
screen output before using the numbers.

Each TSV row holds phase, mapping, hexadecimal PC and decimal cycle count.
The profiler charges the CPU cycle delta of each emulator step to its
starting PC, including interrupt entry if triggered during that step.
The AUX handler records the physical bank on opcode fetch. Other reads
are grouped as main, including firmware and Language Card memory.
Page mode groups 256 bytes. Region mode uses the 0.25 address layout.
Use --gnu only for the 64-bank GNU guest. Kernel and application code
can reuse addresses. Overlay changes, PID changes and Language Card
aliases are not distinguished within one mapping. Symbol mode shows the
nearest preceding label, an estimate that can include unrelated code.
Use --labels with matching ld65 labels from the kernel or an application.
GNU names assume the distributed page order and bank allocation.
The profiler measures CPU work, not host latency or a hardware trace.

See bash/gnu/BENCHMARK.md for the two-release comparison.

## Regenerating the GNU layout profile

The TSV includes an instruction hit count in addition to cycle totals.
Run the interactive workload above on the training image, keeping its
matching symbols. Generate the ranking before rebuilding the target.

    python3 tests/profile-hot.py bash.tsv tests/symbols > hot.json
    mv hot.json bash/gnu/hot.json
    PROFILE_DIR=tests/symbols sh rebuild.sh

The 0.25 distribution uses the 0.23.1 training image. The ranking
counts entry PC visits in phases 7 through 10. A tail transfer to an
entry also counts. The packer places high-frequency entries first and
fills gaps by size. This profile targets interactive use. It does not
estimate pairwise call frequencies or predict script performance.

For a 64-bank 0.25 trace, verify the number of load instructions in
each unrolled kernel copy loop with the following command.

    python3 tests/profile-copy.py bash.tsv
