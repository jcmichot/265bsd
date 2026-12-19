# 2.65BSD release history

## 0.25

- Correct pointer differences, including negative distances. Preserve
  local static storage across calls and copy packed records by value.
- Accept enumerators with implicit values and explicit integer literals.
  Store LR shift and reduce indices together in /lib/pcc.tbl.
- All 24 original K&R cases pass on the Apple2js 65C02 core.
- Split the compact parser reductions and separate record copies and
  arithmetic from the recursive code generator. Each function must fit
  within one native 12 KiB bank for osplit and bld.
- Share the AX operand restore sequence to keep the bootstrap generator
  within its 16 KiB execution window.
- Pass the RAMRD or RAMWRT switch index in X on every native bank copy,
  including the second half of a 1 KiB transfer.
- Keep the compact lexer tables resident across parser bank switches.
- Leave the scanner window at $bc00 free in the extended parser. Split
  long record-copy literals to fit the bank trampoline argument buffers.
- Verify that two native builds of all eight PCC executables match byte
  for byte. The second generation passes all four additional K&R tests.
- Speed up the MP1 gate in Hack by decoding common memory instructions
  without a byte loop.
- Move the host documentation to docs and update the Apple2js screenshot.

## 0.24 - Hack 1.0.3

- Cross-build Hack for direct 65C02 execution in RAMWorks. Install the game
  in /usr/local/bin and help, symbols, rumors and notices in /usr/games/hack.
  Save and resume games on V7 and keep a persistent score list for hack -s.
- Profile startup, turns, combat and stairs with repeatable inputs. Group
  hot code and first-attack routines by page. Keep arithmetic, formatting,
  object groups, probabilities, property timers and dog scoring resident.
  Scan the map by column and draw rooms in the process bank.
- Batch map and status output, compress temporary maps and combine short
  level writes. Preserve the full save format. Show an Apple80 spinner
  while loading and clear the foreground screen on Ctrl-C. Test interrupts
  during loading and play. Make ls interruptible during scans, sort and output.

## 0.23 - GNU Bash and Readline

- Keep /bin/sh as the console shell and /bin/bash linked to /bin/bash-1.14.7.
  Cross-build the separate experimental /bin/bash-2.05b from GNU sources.
  Include parser tables, help, lexical overlays, expression evaluation,
  sparse arrays, numeric subscripts, substitutions, pattern removal, tests,
  conditionals, loops and logical connections. Move compound V7 parsing to
  /lib/shparse and retain the simple command path.
- Add interactive word editing, reverse search, transpose, yank, undo,
  completion and history. Handle job selection and background resume.
  Test both parser versions, two concurrent groups and low-memory behavior.
- Execute GNU code and Readline directly in RAMWorks. Preserve nonlocal
  returns and rebase the environment. Lease banks 36 through 63 for the
  shell lifetime after checking processes, extended allocations and tmpfs.
  Group hot GNU, Readline and libc code using interactive profiles.

## 0.22 - Kernel, banking and performance

- Add scheduled MP1 a.out execution, a host cross-linker, BRK 81, wider
  offsets, 65C02 call gates, instruction caching and private snapshots.
  Preserve the MB1 ABI. Test fork, pipes, execve and failure recovery.
- Shorten bank switches, tail transfers and leaf vectors. Read parser and
  callback words directly. Use zero-page operands and a specialized cc65
  byte multiplier. Align the V7 buffer, copy only live stack bytes, unroll
  block transfers and stream interior blocks directly into the MP1 window.
  Cache services and skip zero pages and empty sector suffixes.
- Add V7 descriptor services, WUNTRACED and Apple2js profiling by phase,
  PC and AUX bank with SmartPort read and write counts.

## 0.21 - Processes and memory

- Assign process groups to launches and pipelines. Expose PGID in jobs,
  support PID selection in fg, bg and wait, and provide group signals,
  waitpid, getpgrp, setpgid and killpg.
- Reserve MB1 data frames and reuse spare frames for code. Add mbcalloc,
  mbrealloc, mbsize and overlapping mbmove. Separate service caching
  from process snapshots and retain the 128 KiB disk fallback.

## 0.20 - V7 programs, libraries and shells

- Expand libc and the V7 toolset. Add compact lex, yacc and awk. Port sed,
  grep and egrep. Stream sed input in 512-byte blocks and separate script
  compilation from execution. Share regex code with ed and vi. Cache overlays
  and displaced callers in RAMWorks with a disk fallback.
- Install arithmetic, backgammon, chess, fish, fortune, hangman, quiz and
  lantern alongside mbtest in /usr/local/bin. Both shells search /bin,
  /usr/bin and /usr/local/bin. Completion follows PATH. Keep ls unchanged
  and provide the aliases l='ls -la' and lf='ls -FCa'.
- Add longer variable values, private environments, execve, environ,
  setenv, unsetenv, putenv, env, printenv, export and temporary assignments.
  Add dup2, FIFO nodes, mkfifo, scheduled input redirection and four shared
  128-byte pipe buffers. Group sources in kernel-src and host tools in tools.

## 0.19 - Heap checks and terminals

- Check heap boundaries and mark both ends of freed blocks. Report detected
  corruption on the console and in /var/log/messages. Extend vi to 64 KiB.
  Add banked application memory, terminal dimensions, curses and drivers
  for Apple80, UltraTerm, serial and Telnet.

## 0.18 - Allocation and system identity

- Add brk, sbrk, malloc, calloc, realloc and free with 16-bit pointers.
  Use xmalloc with RAMWorks and swap for larger allocations. Reduce copies
  and disk reads. Add /etc/hostname, uname options and df path arguments.
  List AUX last.

## 0.17 - First public release

- Publish 0.17.4 on GitHub with Apple //e Enhanced scheduling, RAMWorks,
  V7 and ProDOS volumes, shell tools and the native PCC-based K&R toolchain.
  Add Phasor detection and VIA timer IRQ support.

## Program notes

[Console manual](manual.md)

## Hack 1.0.3

On Apple80 a spinner in the top right shows direct MP1 loading activity.
Press Ctrl-C to interrupt foreground loading. See the [profile](tests/hack-profiles/0249.md).

With 4 MiB RAMWorks and an 80-column console, run `hack -F` for a Fighter.
Use `?` for help, `i` for inventory and `S` to save. Run `hack` to resume.
The [port notes](ports/hack/README.md) describe the cross-build and limitations.

## Shell environments in 0.25

GNU Bash 2.05b and Readline run on the 65C02 with 4 MiB RAMWorks.
The shell takes time to start. On smaller systems the launcher returns
to the existing shell. GNU Bash leases 28 RAMWorks banks on demand and returns them on exit.
GNU code and Readline now execute directly in RAMWorks. C applications
built with the MP1 and MB1 packers also use direct instruction fetches.
See the technical notes for the memory map and current limits.
See [CPU profiling](tests/PROFILING.md) and [Bash benchmarks](bash/gnu/BENCHMARK.md).

    /bin/bash-2.05b --version
    /bin/bash-2.05b -c 'echo PIPE65 | /bin/cat'
    /bin/bash-2.05b --norc -i
    echo $BASH_VERSION
    exit

/bin/sh remains the default. /bin/bash and /bin/bash-1.14.7 are hard
links to the same partial GNU Bash 1.14.7 port. Both shells distinguish
local variables from exported values. Use set to see both kinds.

    export PROJECT=265BSD
    env | grep PROJECT
    PROJECT=test printenv PROJECT
    printenv PROJECT
    unset PROJECT

Use jobs to see process groups. The following test sends 2048 bytes
through a V7 FIFO between two scheduled programs.

    mkfifo /tmp/channel
    consume < /tmp/channel &
    produce > /tmp/channel
    wait
    rm /tmp/channel

## Command search and games

Both shells start with PATH=/bin:/usr/bin:/usr/local/bin. Use Tab to
complete a command. Optional programs live in /usr/local/bin. Data files
for the games are under /usr/games. Press Escape to leave a game.

    echo $PATH
    ls /usr/local/bin
    arithmetic + 12
    quiz state capital
    man backgammon

## Shell shortcuts

In both interactive shells, l runs ls -la and lf runs ls -FCa. Use /bin/ls for the original defaults. Bash also accepts unalias l and unalias lf. The sh shortcuts are fixed and do not expand inside sh script files.

## V7 regular expressions

Use grep for basic regular expressions, egrep for extended expressions
and fgrep for literal text. Quote patterns so the shell leaves ^ and |
intact. The same basic syntax works in sed, ed and vi. The extended
syntax also works in awk.

    grep -n '^root:' /etc/passwd
    ls /bin | egrep '^(grep|egrep|fgrep)$'

## V7 stream editor

The 0.20.4 release ports Research Unix V7 sed. It reads files in 512-byte blocks. The old 4095-byte whole-input limit is gone. Pattern and hold spaces each accept up to 1024 bytes. Use man sed for commands and limits.

    sed -n '1,5p' /etc/motd

## Lex, yacc and awk

The 0.25 image includes compact implementations of lex, yacc and awk. The host builds the three binaries for the 65C02. Native PCC can compile small generated C programs. The examples below use a fresh working directory with no previous generator output.

~~~sh
cd /usr/src/lang
awk -f bykey.awk rows
lex math.l
yacc -d math.y
cc -o math y.tab.c
cat formula | math
~~~

The calculator prints `answer 14`.

