# Memory performance on the Apple IIe

These are Apple2js emulated CPU cycles with the 65C02 and the slot 1 VIA timer enabled. The base configuration has 64 KiB main plus 64 KiB auxiliary RAM. The expanded configuration has 64 auxiliary banks. SmartPort latency in this harness does not model a physical drive.

Each kernel compiled the same test source once. Both memory configurations ran the resulting program five times, including the first launch. Each row compares medians. A positive change means more cycles. The BRK interval begins at the memory gate ($0820) and ends at the next instruction in the application window. It includes return overhead and any intervening scheduling. Whole commands include shell, loading, console and scheduler overhead. The test harness samples the prompt every 2,000 instructions. IRQ timing and sampling affect small differences.

| Memory | Workload | 0.19.0 | 0.19.1 | Change |
| --- | --- | ---: | ---: | ---: |
| 128 KiB | 20 ordinary operations | 384,942 | 408,895 | +6.22% |
| 128 KiB | Heap command | 2,518,531 | 2,556,045 | +1.49% |
| 128 KiB | One successful malloc | 14,484 | 14,803 | +2.20% |
| 4,160 KiB | 20 ordinary operations | 433,267 | 440,448 | +1.66% |
| 4,160 KiB | Heap command | 2,822,951 | 2,853,700 | +1.09% |
| 4,160 KiB | One successful malloc | 14,484 | 14,803 | +2.20% |
| 128 KiB | 22 extended operations | 4,646,684 | 4,635,993 | -0.23% |
| 128 KiB | Extended command | 6,832,297 | 6,831,058 | -0.02% |
| 4,160 KiB | 22 extended operations | 5,991,955 | 6,000,954 | +0.15% |
| 4,160 KiB | Extended command | 8,424,863 | 8,433,513 | +0.10% |

The malloc sample uses the two successful requests per trial (240 and 1,500 bytes). It excludes the 8 KiB request that must fail. The ordinary workload also covers a moving realloc, calloc, free, brk and sbrk. Extended operations cover allocation, release, extent queries and reads and writes across boundaries. Compare each configuration to its own baseline. The result is not a prediction of physical RAMWorks versus disk speed.

The ordinary fast path loads no overlay. Moving realloc still exchanges eight 512-byte code blocks. Extended operations exchange 20 blocks in both versions. When the RAMWorks preload succeeds those transfers use auxiliary memory. These counts exclude user data and swap traffic. Both versions load two guard sectors and save and restore 1 KiB of shell state per invocation.

## Fault path

Ordinary successful operations never load the diagnostic overlay. On a fatal memory fault or a normal exit with a live heap, the system reads eight sectors and restores eight scheduler sectors, in addition to filesystem I/O. The console line is flushed before the V7 append. This separate path is excluded from the timing table.

The regression program exercises front and rear guard faults, double free, an interior free, invalid realloc, damaged metadata, corruption found at exit, a clean exit with two live allocations and a saved-stack fault. It checks the exit status, the absence of the terminated task from ps, console output at the disk write boundary, tail output and the independent V7 file contents. The final clean case verifies ENOMEM, EFAULT and the two-byte poisoning policy. See guards-current.log.

## Reproduction

From the repository root with the Apple2js dependencies available, set DEPS to their directory and BASE to the original 0.19.0 image.

```sh
export PYTHONPATH=.
python3 tests/guard-bench.py "$DEPS" "$BASE" 265bsd-025.po
EXTENDED=1 python3 tests/guard-bench.py "$DEPS" "$BASE" 265bsd-025.po
python3 tests/guards-current.py "$DEPS"
python3 tests/heap-child.py "$DEPS"
python3 tests/heap-gaps.py "$DEPS"
python3 tests/memory-current.py "$DEPS"
FAIL_PRELOAD=1 python3 tests/memory-current.py "$DEPS"
```

The cycles-base and cycles-bench logs contain ordinary trials. The xbase and xbench logs contain extended trials. The guard test intentionally corrupts a private heap and saved stack in disposable image copies.
