# 265BSD technical notes

# GNU Bash 2.05b for 265BSD

The cross-build uses the original GNU archive in contrib. The interactive
loop, Readline, parser, expansion, builtins and jobs run on the 65C02.
The host generates tables and compiles the program. It is not involved
in command evaluation. The boot shell is still /bin/sh. The inode shared
by /bin/bash and /bin/bash-1.14.7 belongs to the earlier port.

## Memory and switching

The launcher is a 4 KiB MP1 supervisor. RAMWorks bank selectors come
from the kernel scan. On 64-bank machines the kernel lends Bash
28 banks at launch. Twenty hold 22 pages of 2 KiB each. Four pairs
are available to a single GNU session and its children. Each pair holds
one guest and one snapshot of auxiliary Language Card RAM. The last
guest exit or exec returns all 28 banks. The process slot limit goes
from 64 to 35 during the lease. Launch fails if high slots, extended
allocations or tmpfs pages already occupy the required range.
The cross-compiler emits 407 pages for the GNU units including
Readline. The 65C02 executes them directly from $0800-$97FF and
$A000-$BFFF in RAMWorks. The linker resolves addresses before packing.
The supervisor loads a page from V7 on first use and records its
hardware selector. The next call selects the bank without a page copy.
The host sorts the initial builtin table after relocation. GNU still
sorts replacement tables at runtime.

The data bank contains the private zero page, hardware stack, heap,
globals, resident cc65 code and a downward-growing software stack at
$8000. Environment strings move to $7900-$7AFF. The relay saves return
addresses in a parallel stack at $7B00-$7BFF indexed by the hardware
stack pointer. This leaves 1024 bytes for the C stack. A deeply nested
call chain can still exhaust either stack. The mirrored gate at
$9B00-$9CFF temporarily selects main ZP while running banked code.
A register-only operation needs no transition. A data reference uses
a short relay in the process bank. Frequent library calls use compact
vectors. Nonlocal jumps save the actual caller PC and stack position.
The call gate restores the previous selector on return. A callback
uses a 16-bit index. Guest fork snapshots the data and language RAM.

The $9000 window in the data bank still serves seven preassembled
cc65 library pages and seven callback/parser table pages. The parser
and callback tables use direct word reads after the first page load. A selector write
is much cheaper than a full page transfer but data-heavy code still
issues many writes. Only one independent GNU session can hold the
lease. Smaller machines return to the original shell.

The 0.25 packer ranks GNU entry points by measured hits during warm
input and execution. Small cold fragments fill gaps between hot routines.
Twenty leaf functions and ten zero-page or indirect instructions use
compact vectors at $9CA0. They keep the return PC on the main stack and
select the data bank briefly. Only helpers that cannot call the kernel
or reenter GNU may use this path. The code bank is restored on return.

Kernel copies process four bytes per loop for 512-byte blocks and two
for cached 256-byte pages. COPYBOOT installs both loops in the Language
Card before the first probe overlay replaces its boot-time source.

The supervisor defers signal callbacks to safe points in the C runtime.

## Compatibility limits

Startup and interactive input are slow. A short command can switch
windows more than 12000 times. Guest execution masks hardware IRQs.
Kernel calls give the scheduler control. A loop without kernel calls
can monopolize the CPU. There is no MMU or hard memory isolation.

The process ABI provides eight descriptors, paths up to 47 bytes,
a flattened 160-byte argument area and 512 bytes of environment storage.
The original quoting and empty argument boundaries cannot always be
recovered. The port can catch INT, TERM, ALRM, USR1 and USR2. POSIX
signal delivery, job notifications, descriptor flags, floating point
formatting and terminal modes have limits. Only apple80 has been exercised
interactively. The GNU regression suite has not been validated in full.

## Process services in 0.25

The shell keeps 24 cells of 48 bytes at $6B00. Three terminal cells
and the final PATH cell have fixed addresses. The other cells form a
small arena. A long binding takes consecutive cells, up to 159 bytes
including its name and equals sign. Fragmentation and the command line
limit can reduce that maximum. Export flags live outside the overlay.
A variable assigned before a command is exported for that command.
The shell restores the previous bindings afterwards. Temporary command
environments and parenthesized groups share a snapshot and cannot nest.
The console reads /etc/hostname when init starts a new session.

The linker marks native PCC programs using the environment API with
A_PROC and a 512-byte BSS reservation. Code and ordinary data must then
fit in 6912 bytes. The process owns the strings at $9B00-$9CFF and a
NULL-terminated vector at $9DA8. The limit is 32 bindings and 512 bytes
including terminators. The heap stops below the strings. Other native
programs retain their original heap ceiling. Include stdlib.h for
getenv, setenv, unsetenv and putenv. Include unistd.h for environ and
execve. putenv copies the binding. Reacquire pointers after any edit.

fork copies private bindings. execve accepts a scheduled 65C02 image
and an explicit environment. The loader validates the vectors before
replacing the image. Native arguments after argv[0] are joined with
spaces in the existing 159-byte argument field. This ABI cannot preserve
every quoting distinction. Synchronous A_CALL commands continue to use
the foreground interface. They cannot be targets of BRK execve.

The EXSYS overlay occupies seven disk blocks in slot 7 of the kernel
overlay area. Its scratch space ends at $B7FF. On machines with at least
five auxiliary banks, verified preloads use $B200-$BFFF of logical
bank 3 and the existing PROC snapshot in bank 4. On smaller systems
the gate reads EXSYS and restores PROC from disk. No MMU is required.

A native pipe pair shares a PGID. fork inherits it and exec preserves
it. jobs prints PID, PPID, state, PGID and turns. fg, bg and wait
accept a live member PID. kill -TERM -12 addresses group 12. Native
waitpid accepts a child PID or -1 and WNOHANG. The exit code occupies
the high byte of the status word. The shell still has one console,
without terminal sessions or a separate tty per job.

dup2 shares the open file description, including its offset. mkfifo
creates a V7 node with mode 010644. Four 128-byte rings are shared
between anonymous pipes and active FIFOs. A FIFO keeps its name after
the last close but discards buffered data. Start the reader first.
The first empty read waits for a writer. Opening an endpoint does not
block. The scheduler retries blocked transfers. Synchronous commands
use the existing capture and file interfaces.

## Command search and games

Both shells start with PATH=/bin:/usr/bin:/usr/local/bin. Use Tab to
complete a command. Optional programs live in /usr/local/bin. Data files
for the games are under /usr/games. Press Escape to leave a game.

    echo $PATH
    ls /usr/local/bin
    arithmetic + 12
    quiz state capital
    man backgammon

The process loader, the foreground loader and the pipe classifier
share findCommand in kernel-src/hw.s. A slash bypasses PATH. The final
variable slot holds PATH outside the scheduler scratch area. The value
can contain up to 42 characters. After the listed directories, a bare
name still falls back to the current directory for native build scripts.
Use explicit paths in untrusted working directories. A new console
shell gets the default PATH on respawn.

Games are cross-built as individual 65C02 a.out commands. They need no
host process at run time. The V7 reference files are in contrib/v7/games.
The active ports and console adapter are in x80/games.

- fish retains the V7 card logic and corrects the order of the mark arguments.
- backgammon uses compact move records and examines up to 128 candidates.
  It retains the V7 human move interface including voluntary passes.
- arithmetic retains operand weighting. Enter q for counts. Timed scores
  and floating point averages are omitted.
- fortune uses integer reservoir sampling. hangman uses a 3866-word
  subset of the V7 dictionary and accepts a custom word list.
- quiz keeps the V7 answer grammar, including optional text and alternatives.
  The supplied tables reflect 1979. The original index entry pointing
  outside the distribution to a private German file has been removed.
- chess uses V7 center weights with a new one-ply 65C02 engine. The
  PDP-11 search routines, book, saved games and draw rules are absent.
- lantern is an original exploration game. V7 wump is not included.

## V7 regular expressions

Use grep for basic regular expressions, egrep for extended expressions
and fgrep for literal text. Quote patterns so the shell leaves ^ and |
intact. The same basic syntax works in sed, ed and vi. The extended
syntax also works in awk.

    grep -n '^root:' /etc/passwd
    ls /bin | egrep '^(grep|egrep|fgrep)$'

The original grep.c and egrep.y are in contrib/v7. The driver in
x80/re adapts V7 selection, counters and output to the foreground ABI.
It reads 512-byte blocks, accepts lines of up to 1024 bytes and stores
up to 510 bytes of patterns. The command returns 0, 1 or 2 internally.
The foreground loader reports both failure cases as shell failure.

The basic engine shares sed bytecode, bracket sets, nine captures and
backreferences. It bounds recursive matching at 12 levels. grep limits
each pattern to 255 bytes and compiled code to 256 bytes. The extended
engine uses the V7 egrep grammar with a precedence parser and computes
follow sets on demand. It allows 95 tree nodes including the end marker,
eight character classes and six nested groups. Both target ASCII text.
Modern POSIX intervals and named classes are outside this V7 subset.

grep and egrep link their engines directly. sed separates compilation
and execution once per invocation. The editors and awk share a resident
bridge at $8000-$81FF. On the first regex request the bridge saves
the caller bytes, loads /lib/bre or /lib/ere at $8200, and saves the
pristine engine before its first instruction. Subsequent requests copy
code in both directions via Xapi.aux, using 512-byte chunks. No edited
text, open file or match pointer lives in a cached code frame.

The bridge uses the exclusive foreground MB1 windows $1000-$1FFF.
awk needs 14 chunks across logical banks 2 and 3 (four AUX banks total).
ed and vi need 22 across banks 2 through 4 (five AUX banks total).
Logical indices go through bankmap. The cache lasts for one command.
Another command may reuse those frames. No allocation persists across
exec. The engine is reinitialized for each call. This is a code cache,
not a cache of compiled patterns.

With insufficient banks, the bridge reloads the engine and restores the
caller via VFS for each attempt. Keep the binaries at their installed
paths. vi has four 512-byte text pages, a literal fast path and a
511-byte line limit for regex searches. Editor replacement text remains
literal. Use sed for capture expansion or longer lines.

Run tests/regex-bench.py with the Apple2js dependency directory and an
AUX bank count of 1 or 64. Set NO_RX_CACHE=1 for a control on a private
disk copy. MEASURE fields are banks, program, lines, CPU cycles, SmartPort
reads, SmartPort writes and overlay VFS reads. Command startup and
screen output are included. See tests/regex-bench.tsv for measured runs.

## V7 stream editor

The 0.20.4 release ports Research Unix V7 sed. It reads files in 512-byte blocks. The old 4095-byte whole-input limit is gone. Pattern and hold spaces each accept up to 1024 bytes. Use man sed for commands and limits.

The original files are in contrib/v7/sed. The port in x80/sed uses two overlays. The foreground loader starts /bin/sed at $8000. sed0 compiles addresses, regular expressions, labels and commands. The resident page calls the VFS to load /lib/sedrun at $8100-$B3FF. The interpreter reuses compiled pointers at $B400-$BFFF. The linker bounds the two images and the build compares their shared layouts. The substitution buffer uses foreground scratch at $7100. No temporary file or extra RAMWorks bank is required for this handoff.

The script compiler accepts up to 47 commands and 1800 bytes of compiled expressions and text. Lines exceeding the buffer limit produce an error. Pattern matching uses the V7 bytecode and a bounded recursive matcher. The shell preserves quoted spaces in sed arguments. As with other foreground overlays, pipelines use the shell's staging area. For large inputs, supply the filename directly. The w command opens and truncates its output during script compilation.

    sed -n '1,5p' /etc/motd

## Lex, yacc and awk

The 0.25 image includes compact implementations of lex, yacc and awk. The host builds the three binaries for the 65C02. Native PCC can compile small generated C programs. The examples below use a fresh working directory with no previous generator output.

Definitions, literal strings, character classes, dot and greedy *, + and ? are available. The longest candidate wins, with ties in source order. No backtracking within a rule, groups, alternation or start conditions. Input is split at LF or 128 bytes. Up to 16 definitions, 24 rules and 2048 source bytes.

Limits: 2048 source bytes, 15 terminals, 30 user symbols, 23 productions, 94 item positions, 39 states and 46 parser stack entries. Symbols must be at most 13 bytes. No error recovery, typed values or mid-rule actions.

BEGIN, END, NR, NF, $0, $1 to $32, $NF, FS, OFS, length(), print, printf (%s and %d), next, exit, assignments, +=, -=, ++, integer arithmetic and comparisons. Patterns support /text/, ~, !~, dot, anchors and star. Use for (k in a) print k,a[k] to iterate keys.

The original Research Unix sources are preserved in contrib/v7. The implementations in x80 use the foreground ABI. The SLR generator computes nullable, FIRST and FOLLOW sets, then builds LR(0) item sets. Shift wins an unresolved shift/reduce conflict and the earlier production wins a reduce/reduce conflict. Generated programs still have to fit the 7424-byte BRK link limit. Use a pipe because shell input redirection appends a file argument.

~~~sh
cd /usr/src/lang
awk -f bykey.awk rows
lex math.l
yacc -d math.y
cc -o math y.tab.c
cat formula | math
~~~

The calculator prints  `answer 14`.

## V7 utilities and libc

The 0.20.1 image added cal, checkeq, comm, factor, false, fgrep, join, look, primes, random, split, true, tsort, tty and yes. Use man followed by a command name for options. The external true and false binaries coexist with shell builtins.

The PCC library adds time, alarm, sleep, index, rindex, swab, ltol3, l3tol, atol, srand, rand, dup, pipe, kill, isatty, mkdir and rmdir. See man v7lib. PCC handles the 32-bit return from atol. The routines use the 65C02 calling convention and the local BRK interface.

Each reader in a two-input filter copies a block from the shared BRK window into a private 128-byte buffer before writing output. For repeated keys, join rewinds the second input using its logical byte offset. Use sorted LF-delimited text and a seekable second file. Field lists are limited to 20 fields per input line and 383 bytes per line.

Use fgrep for literal patterns. The combined pattern limit is 1024 bytes including terminators. Input lines may contain 511 bytes. Use look with an explicit file when the dictionary is absent. Use shell redirection for uniq output. Numeric factorization uses unsigned 32-bit values.

**Release 0.25 · Apple //e Enhanced · 65C02**

[Memory](#memory) · [Processes](#processes) · [Hardware](#hardware-and-timing) · [Storage](#storage) · [Toolchain](#native-toolchain) · [K&R tests](#kr-compatibility)

## System limits

| Resource | Current limit |
| --- | --- |
| Address space | 64 KiB visible at a time |
| Physical RAM | 64 KiB main plus 1–64 auxiliary banks of 64 KiB each |
| Scheduled processes | 4–64 slots, user PIDs 8–254 |
| BRK process image | 7,680 bytes for code, data and BSS, plus 512 bytes for context |
| Synchronous command | 16 KiB execution window, with overlays for larger programs |
| Open files | 8 descriptors per process, 31 shared open-file entries including 2 for the console |
| Local storage | V7 root plus up to 16 secondary mounts, 65,535 blocks of 512 bytes per disk |
| V7 inodes | 8,192 on the supplied root, up to 1,016 per writable secondary volume |

The minimum configuration runs the shell and `vi`. The PCC self-build was verified with 64 auxiliary banks, or 4,160 KiB including main RAM. That figure describes the test configuration. The minimum RAM required for a full self-build has yet to be established.

## Boot and initialization

The boot loader loads the kernel into main RAM. The kernel identifies the boot controller, probes memory and expansion slots, selects a timer and checks the V7 superblock and root directory. The boot banner is followed by the hardware inventory from `cards`.

The kernel writes boot records to `/var/log/messages`. Each boot starts with a `***BOOT***` marker. `dmesg` reads the file from disk. A valid calendar clock is required for wall-clock timestamps.

The kernel's `init` supervisor starts the console shell. At startup, `/etc/rc` runs `mount -a`. The welcome message lives in `/etc/motd`.

```sh
cards
dmesg
sysctl kern.maxproc
systat -banks -1
systat -irq -1
mount
df -h
df -i
```

## Memory

The 65C02 is an 8-bit CPU with a 16-bit address bus. Apple II soft switches select which memory responds to a read or write. The CPU can read from auxiliary RAM and write to main RAM at the same address. RAMWorks extends this mechanism by selecting one of several auxiliary banks.

### Bank discovery

The kernel writes a distinct signature through each of 64 possible selectors at `$C073`. It then reads the signatures back from code running in the Language Card. If two selectors address the same physical memory, the second signature overwrites the first. The resulting `bankmap` lists distinct banks and reserves auxiliary bank 0 for video and shared buffers.

### Address map

| Address | Use |
| --- | --- |
| `$0000–$00FF` | Zero page, runtime registers and pointers |
| `$0100–$01FF` | 256-byte hardware stack for calls, saved registers and interrupts |
| `$0400–$07FF` | Text page in main and auxiliary RAM |
| `$0800–$087F` | Resident overlay gate after boot |
| From `$1000` | Resident kernel in main RAM |
| `$6000–$7FFF` | Saved process context in an assigned auxiliary bank |
| `$8000–$9FFF` | BRK process window, including its final 512-byte context block |
| `$8000–$BFFF` | Alternative window for synchronous commands and overlays |
| `$C000–$CFFF` | I/O, soft switches and slot ROMs |
| `$D000–$FFFF` | System ROM or Language Card RAM, depending on switch state |

Overlapping ranges reflect different mappings and execution modes. For example, the scheduler loads its `PROC` overlay at `$A000–$BFFF`. A synchronous command can reuse that area once the scheduler has returned. The linker configuration in `kernel-src/bsd.cfg` defines these windows. There is no hardware memory protection between processes.

## Processes

### Slots, PIDs and parentage

The scheduler sets its capacity to `min(64, max(4, auxiliary_bank_count))`. The four-slot minimum relies on disk swap when RAM is scarce. A slot identifies an entry in the kernel table. Its PID identifies the current occupant.

| PID | Owner |
| --- | --- |
| 0 | Kernel |
| 1 | `init` |
| 2–7 | Reserved for system tasks |
| 8–254 | Console shell and scheduled user processes |

The allocator wraps from 254 to 8 and skips live PIDs. `init` adopts orphaned children and restarts the console shell with a new PID when the session ends. It shares the kernel stack with the console shell. There is no separate `/etc/init` executable or `getty`/`login` chain.

### Execution modes

**BRK processes** have a PID, file descriptors and a resumable context. They enter the kernel through the 65C02 `BRK` instruction. Examples include `cat`, `echo`, `sleep` and `wc`.

**Synchronous commands** use the `A_CALL` interface. The loader calls them in a 16 KiB window. Commands such as `vi`, `ls` and `find` yield at selected points. Other commands, including compiler passes, can occupy the CPU until they return. A periodic IRQ does not make every command independently schedulable.

### Context switching

Eligible relocatable processes can run directly from a selected auxiliary bank in cooperative mode. With IRQ scheduling enabled, the kernel saves and restores process images in 512-byte blocks. It uses auxiliary RAM first, then the reserved disk swap area. Swap counters therefore include transfers that never reached the disk.

On a 128 KiB machine, auxiliary bank 0 can temporarily hold a process in the space used by `ed` for undo. Opening the editor may move that context to disk. A large synchronous command that yields can require 34 blocks to preserve its working state. With at least three auxiliary banks, the kernel can borrow the shell cache for this operation.

`fork()` copies the parent's state and shares open-file descriptions. If the child runs in the next slot, it can reuse the current image after the parent has been saved. `exec()` replaces the image. `waitpid()` collects a child's exit status. Pending signals are handled as the process resumes.

Use jobs to identify each process group. Short commands also consume PIDs.

### Console and pipes

The 80-column display interleaves characters from main and auxiliary text memory. The console uses `80STORE` and `PAGE2` while scrolling. Apple80 remains the boot console. All drivers share one console and the Apple keyboard. There are no independent remote sessions.

The loader reserves four 512-byte blocks in AUX0 at $8800–$8FFF, outside the temporary file pool. The Language Card entry at $D0D0 saves the processor flags, disables IRQs, selects bank zero and enables RAMRD for the driver. It restores main reads and flags on return. Apple80 keeps its local fast path. Driver state occupies $E062–$E06F. The linker bounds the adjacent shell storage.

- **UltraTerm** uses the Videx ROM signature $38, $18, $01, $87 at slot offsets 5, 7, 11 and 12. The probe temporarily exposes the slot 3 ROM when necessary. It skips the boot slot. Only `console ultraterm` programs the CRTC and switches video. The experimental mode uses 132 visible cells per row, 24 rows, a 4 KiB circular screen and the $CC00 page window. ROM variants with a different signature will not match.
- **Serial** uses an SSC at 9600 8N1 with a VT100-compatible peer. Supply columns and rows together. Defaults are 80 and 24. Supported ranges are 40–132 columns and 12–60 rows.
- **Telnet** uses W5100 socket 3. First configure the interface, for example `ifconfig 192.0.2.65 255.255.255.0 192.0.2.1`. Then run `console telnet 192.0.2.10 2323 100 30` with the actual address and port of a trusted terminal peer. The Apple opens the connection and the peer controls the shell. This requires a terminal peer, not a remote login server. The connection is cleartext and unauthenticated. Use an isolated network. The driver accepts Telnet NAWS within the same limits as serial and falls back to Apple80 on disconnect. The CS8900A stack does not support this console. Socket polling and SEND completion can delay interrupts. The existing `telnet` client and `telnetd` command are separate.

Interactive sh and Bash refresh three shell variables at line entry and submission. The default environment exports COLUMNS, LINES and TERM. BRK 54 with argument 0 returns columns and rows at $9F80 and $9F81. Argument 1 takes a zero-based row and column in the same bytes and rejects off-screen coordinates. The libc wrapper accepts descriptors 0 through 2 for the shared console and reports zero pixel dimensions. There is no SIGWINCH.

#### Native curses

The library provides immediate-mode output on one screen. There is no window tree, terminfo database, color API or deferred refresh. `getch` reads the console. `refresh` and `endwin` require no screen-buffer copy. Link with `cc -c demo.c` followed by `cc -o demo demo.o -lcurses`. The same routines are available through libc for single-source builds.

```c
#include <sys/ioctl.h>
#include <curses.h>
struct winsize ws;

main()
{
    if (ioctl(1, TIOCGWINSZ, &ws) == ERR)
        return 1;
    initscr();
    move(LINES / 2, COLS / 2 - 3);
    addstr("265BSD");
    refresh();
    getch();
    endwin();
    return 0;
}
```

The tests in `tests/console-current.py` compile and execute a native program. `tests/devices-current.py` drives simulated slot ROMs, registers and socket rings. These tests do not verify electrical timing, analog video output, firmware variants or a physical network connection.

The main shell and the partial Bash 1.14.7 port share line editing and history. Ctrl-P and Ctrl-N recall commands, Ctrl-A and Ctrl-E move to the ends of the line, and Tab completes names. Ctrl-K and Ctrl-O delete to the end of the line. At the end of a line, Ctrl-K retains the Apple keyboard's up-arrow function.

Ctrl-D on an empty line leaves the current shell. Interactive Bash returns to its caller. Leaving the main shell ends the console session and triggers a restart by `init`.

Two compatible BRK processes can stream through a 128-byte ring buffer. In `cat file | wc -c`, the producer waits when the buffer fills and the consumer waits when it empties. The buffer size does not limit the total stream length.

Some longer pipelines, redirections and synchronous commands require an intermediate file or buffer. The shell keeps up to 768 bytes in RAM. Beyond that threshold it retains 256 bytes in RAM and uses up to 95 swap blocks, for a limit of 48,896 bytes per materialized stage. Direct paging through `ls -l /bin | less` uses a separate path. `less` and `more` share an inode.

## Hardware and timing

`cards` displays the boot inventory. `cards probe` rescans ROM signatures and network hardware. It leaves the active disk and timer drivers in place.

### Calendar clock and scheduler

The RTC supplies calendar time. The scheduler needs a recurring interrupt to regain control from a running BRK process. A clock can provide a correct date while the system still reports `RTC polling`.

In automatic mode the kernel tries the following sources in order. A candidate must deliver three acknowledged interrupts before the kernel accepts it.

| Source | Nominal rate | Normal quantum | Trade-off |
| --- | ---: | --- | --- |
| Phasor (native or compatible) or Mockingboard, first 6522 VIA | 128 Hz | 8 ticks, 62.5 ms | Reserves Timer 1 on the first VIA |
| ThunderClock Plus | 64 Hz | 4 ticks, 62.5 ms | Depends on card configuration and IRQ delivery |
| AppleMouse II Interface Card | 60 or 50 Hz | 4 ticks at 60 Hz, 3 at 50 Hz | Follows video refresh and requires a controller handshake |
| TimeMaster II H.O. | 1,024 Hz | 64 ticks, 62.5 ms | Higher interrupt overhead for a similar quantum |

### Phasor and Mockingboard

At boot the kernel checks for two independent 6522 Timer 1 latches. It saves and restores their values. The first VIA starts at $Cn00 in compatible mode or $Cn10 in native Phasor mode. The second starts at $Cn80 in both modes. Here n is the slot number. The native probe avoids broadcast writes at $Cn90. The driver leaves the sound ports and mode switches alone. The result identifies the register layout. A compatible card cannot reliably be identified by brand.

The scheduler programs T1 on VIA 1 in free-running mode with a latch of 7988. At 1,022,727 Hz the period is 7,990 cycles. Eight interrupts form one nominal 62.5 ms quantum. The handler checks IFR bit 6 and reads T1CL to acknowledge the timer. If qualification fails, the driver disables T1 interrupts, restores ACR and tries the next candidate. The automatic policy can then select another timer or fall back to polling.

Keep the card in the same mode while the timer is active. Applications that need T1 should select another event timer at boot. Echo+ mode and audio playback are outside this driver.

A No-Slot Clock supplies calendar time without occupying an expansion slot. It cannot provide a scheduler tick. If a slot clock cannot be read, the kernel also tries the No-Slot Clock.

With a working timer, `sleep` and `uptime` can operate without a calendar clock. With only an RTC, the kernel polls it when control returns to the kernel. A process looping without a system call can then monopolize the CPU. Critical kernel sections remain protected during bank switches.

### Ethernet

The network probe skips the boot controller and slots already claimed by other drivers. It first looks for a W5100. Only if that probe fails does it look for a CS8900A.

| Hardware | Network path |
| --- | --- |
| Uthernet II, W5100 | Hardware TCP and UDP sockets. Commands include `ifconfig`, DHCP, DNS, Telnet and FTP. The read-only NFSv3 client uses UDP and supports basic `ls` and `cat` operations under `/net`. |
| Uthernet, Crystal CS8900A | Software IPv4 loaded on demand from `/bin/ping`. Foreground operations on a local /24 include ICMP, UDP and short TCP exchanges. TCP receives only the first response segment. |
| Neither card | Network modules remain unloaded. Local disk and console services remain available. |

## Storage

### Unix V7

The root filesystem follows the PDP-11 V7 layout. A 512-byte block holds eight 64-byte inodes or 32 directory entries. Each directory entry contains a two-byte inode number and a 14-byte name. Tools reading 32-bit file sizes must account for PDP-11 word order.

The first ten data blocks are addressed directly, covering 5 KiB. Larger files use single, double and triple indirection, with 128 addresses per indirect block. The direct-mapped cache has 32 entries on the base machine and up to 128 with RAMWorks.

Writes are synchronous. The disk driver reads back each written block and compares it with the original buffer. This catches a controller that acknowledges a write without storing it. A multi-block update can still be interrupted. V7 has no journal.

### Secondary mounts

Each mount associates a device and filesystem type with an existing directory. A secondary handle uses four bits for the mount slot and ten for the local inode number. The largest whole number of eight-inode blocks that fits is 127, giving `newfs` a limit of 1,016 inodes.

During a secondary write, the kernel temporarily uses the shared superblock buffer for the selected volume. It restores the root context afterward. If verification fails, the affected secondary volume becomes read-only. Other volumes remain writable.

For an existing, writable V7 disk, create the mount point if needed and mount it explicitly in read/write mode.

```sh
mkdir /home
mount -t v7 -o rw /dev/hd3 /home
write /home/test hello
cat /home/test
df -i
```

To mount it at boot, add the following entry to `/etc/fstab`.

```text
/dev/hd3 /home v7 rw 0 0
```

Secondary mounts default to read-only. If `fstab` has no secondary entries, `mount -a` can restore mounts recorded in `/etc/mtab`. The last two `fstab` fields are accepted but ignored. The built-in `fsck` checks the root filesystem only.

### Native memory allocation

265BSD keeps the common heap routines in the Language Card. On the base 128 KiB machine, ordinary allocations do not load an overlay or copy the scheduler. Moving a block with `realloc` can still use the overlay. With at least five auxiliary banks, RAMWorks caches both overlay images.

Each live allocation uses eight bytes of metadata and guards. Freeing a block marks only its first and last payload bytes. Heap corruption triggers SIGABRT and a damaged stack guard triggers SIGSEGV. Diagnostics appear on the console first, then in `/var/log/messages`. Use `ps -m`, `systat -malloc -1` and `sysctl vm.heap` to inspect memory use and errors.

PCC programs linked with the heap routines run as BRK processes. The linker strips optional symbols and sets A_PROC. Ordinary pointers and allocation sizes are 16 bits. The initial break follows the loaded image at $8000. Arguments begin at $9D00. This leaves 7,424 bytes **including the program**, alignment and eight bytes per live allocation. A request for 8 KiB cannot fit. Never pass 65,536 as a single word, since truncation can turn a large request into a small one.

Include `<stdlib.h>` for malloc, calloc, realloc and free. Zero sizes return NULL. calloc checks the product before multiplication. realloc(NULL,n) allocates, realloc(p,0) frees, and failed growth preserves the original block. The allocator searches gaps in an ordered list. Removing a block joins adjacent holes and can lower the break. Heap state follows ordinary process saves and fork.

Include `<unistd.h>` for brk and sbrk. brk(address) returns 0 or -1. sbrk(signed_increment) returns the previous break or (char *)-1. sbrk(0) queries it. Changes cannot cut into a live block. Raw reservations establish a floor for future allocations. Avoid mixing manual changes and libc allocation in the same arena.

#### Extended storage

For larger objects, `xmalloc(0, 2)` reserves 128 KiB and returns a handle. Use `xread` and `xwrite` to transfer data. On a 128 KiB Apple, extended storage uses disk swap. See `man xmalloc`.

Include `<xmem.h>`. Pass sizes and offsets as **two unsigned 16-bit words, low first**. The K&R ABI requires both words, even when the high word is zero.

```c
int h;
char buf[32];

h = xmalloc(0, 2);                /* 128 KiB */
if (h) {
    buf[0] = 42;
    if (xwrite(h, buf, 1, 0, 1) == 1)  /* offset 65536 */
        xread(h, buf, 1, 0, 1);
    xfree(h);
}
```

A positive handle identifies a reservation. Zero means failure. xread and xwrite take (handle, buffer, count, offsetLow, offsetHigh). They return bytes transferred, possibly short on I/O error, or -1 on failure. Buffers must fit inside the program window or the user stack. Unwritten bytes read as zero. xfree returns 0 or -1. xram reports how many 8 KiB extents reside in RAM. Handles belong to the allocating process. The child of fork has no access to the parent's handles. Exit and exec make reservations reclaimable on the next allocation. Never reuse a released handle.

The global directory holds 63 handles. Two 512-byte blocks in AUX0 at $8000 and $8200 hold the directory, extent owners and per-sector validity bits. The temporary file pool skips these blocks. The allocator reserves available RAM first, then 2,048 dedicated 512-byte swap blocks immediately after V7. Physical pages are written on demand. A read-only disk cannot supply new swap extents.

| Auxiliary banks | RAM for xmalloc | Maximum with empty swap |
| ---: | ---: | ---: |
| 1 | 0 KiB | 1,024 KiB |
| 4 | 8 KiB | 1,032 KiB |
| 16 | 16 KiB | 1,040 KiB |
| 64 | 288 KiB | 1,312 KiB |

Banks 3 and 4 contribute $2000-$3FFF when present. Upper windows at $A000-$BFFF start at bank 16, or bank 30 when 64 banks are present to leave room for tmpfs. Reservations round up to 8 KiB. Transfers check the exact requested length. No pointer spans a bank boundary.

#### Memory checks without an MMU

The scheduler loads a 1 KiB guard module at $6B00. Two sectors from the PROC area provide this code. While the scheduler runs, AUX0 $8400-$87FF holds the overlapping part of the shell variable table. Saving and restoring those variables costs 2 KiB of copying per scheduler invocation. There is no such copy per allocation. This reservation reduces the shared temporary pool by two pages.

A live block contains a 16-bit next pointer, a 16-bit length including both guards, two front bytes (A5 5A), the exact payload and two trailing bytes (5A A5). The allocator checks the context, lengths, address order and guards of visited nodes before modifying them. A moving realloc also validates the rest of the list. An invalid free or realloc pointer, a damaged linked list or a guard mismatch terminates the task with SIGABRT (6, status 134). A repeat of the last freed address is classified as a double free until another allocation replaces it. There is no periodic heap scan. The allocator marks the first and last payload bytes DD on release, including a move. A one-byte block has a single endpoint. No quarantine is retained. The next allocation can immediately reuse the address.

The stack has eight A5 bytes at $0100. A broken guard at a return to the scheduler triggers SIGSEGV (11, status 139). An interrupt or a syscall must reach the scheduler for detection. A sampled peak can miss deeper calls between samples. Transfer buffers must fit in the application window or the live saved stack above the trap frame. The syscall path window requires a NUL within 48 bytes. Extended handles carry a process ownership check and a generation from 1 to 127. Generations wrap. A child must obtain its own handles.

* `ps -m` reads the saved image of each eligible process. HEAP-B is the break minus the loaded image end, including holes and sbrk reservations. STACK-PEAK is the sampled depth in bytes. A dash means unavailable.
* `systat -malloc -1` displays one sample. `sysctl vm.heap` shows calls, guard or list faults, invalid pointers, repeated releases, exits with live allocations, rejected buffers or paths and invalid handles. A repeated address is a subset of invalid pointers. Live exits count ordinary heaps remaining at normal trap exit, not leaked bytes. Calls wrap at 65536, event counters at 256.
* `sysctl vm.stack` shows faults and the sampled maximum. Explicit `sysctl kern.textcheck` compares $1200-$4DFF with 30 root disk blocks. Results are 0 for equal, 1 for mismatch and 2 for a read failure. This check is excluded from -a.

The fault reporter runs on the kernel stack at a scheduler boundary. It bypasses shell redirections, flushes a timestamped diagnostic to the console and then appends that line to `/var/log/messages`. The usual signal and status records follow at the next shell logging point. The reporter lives in a separate disk overlay. It loads only on faults or normal exits with a nonempty ordinary heap. On such exits it checks the remaining list and counts live blocks and payload bytes. A leak alone preserves the exit status. Storage errors can prevent logging. If the reporter cannot load, the kernel fails closed with SIGABRT.

For native PCC programs, `<errno.h>` exposes a process-local word for memory calls. Unsatisfied allocations and size overflow set ENOMEM. Invalid extended transfer buffers and stale or foreign handles set EFAULT. These are recoverable errors. Check the return value first. Only inspect errno after a failure. No console or journal traffic is generated for these routine errors.

These are diagnostics. Direct stores can still corrupt the kernel, overwrite both metadata and guards, or bypass a guard. RAMWorks separates saved images and supplies storage for extended objects. It cannot enforce access permissions.

#### Resident heap and overlay cache

At boot, the kernel copies the 65C02 routines in `kernel-src/heap.inc` from the last two sectors of the clock image into the Language Card at $E100-$E3D1. These sectors already travel with the boot overlay. A small routine in the resident I/O area updates block lengths. Each process retains its own break and allocation list. The fast path uses zero-page scratch only during BRK 70.

The allocator walks the ordered list, reuses gaps and adjusts the break when the last block changes. The common path for malloc, free, calloc, brk, sbrk and in-place realloc leaves the scheduler in place. calloc still clears the allocated payload. Growth that cannot fit in place enters the C allocator, which can find a different gap, move the payload and preserve the original allocation if growth fails. The two implementations share the same 4-byte block header.

C4 borrows the same Language Card area for its symbol table. Its frontend marks the resident code unavailable at $E0F2 before writing symbols. The next ordinary heap request uses the C path and restores the two sectors from disk. If either read fails, the flag stays set and subsequent requests retry.

| BRK 70 operation | Disk path, overlay blocks | Cached path, overlay bytes copied |
| --- | ---: | ---: |
| 0.18.3 ordinary heap | 0 | 0 |
| 0.19.3 resident heap | 0 | 0 |
| 0.19.3 fallback for realloc | 8 | 4,096 |
| 0.18.3 extended storage | 21 | 10,752 |
| 0.19.3 extended storage | 20 | 10,240 |

The extended allocator's scratch area now ends at $B7FF. Only 12 blocks of PROC need restoration after loading the eight-block allocator. xfree and xram also skip the validity bitmap read. The figures exclude user data, clearing, metadata, process launches and C4 recovery.

With at least five auxiliary banks, boot caches eight allocator blocks in bank 3 and twelve scheduler blocks in bank 4, starting at $A000. The selector at $D000 enables both copies only after a complete preload. On failure it keeps using disk. The transfer loop masks interrupts for one 256-byte page at a time. No cached overlay operation requires disk reads for code. Data stored in swap can still require disk I/O.

### Large text files in vi

`vi` accepts up to 65,536 bytes including line endings. Positions and EOF use 32 bits. A gap buffer keeps sequential insertions local. Four 512-byte cache pages occupy $B800-$BFFF. The editor claims sixteen 8 KiB extents from the extended allocation map while open, with RAMWorks first and swap for the remainder. Eight extents hold text, eight support one level of copy-on-write undo. A_CALL programs use the shared extent directory directly because process BRK calls require a scheduled user context. Saving an existing root V7 file stages the replacement in the same storage class and preserves hard links. Secondary volumes use direct writes.

### Temporary storage

`/ram` and `/tmp` share a pool of 512-byte pages. V7 retains their directories, inodes and indirect blocks. It also reserves a disk block for each RAM-backed block, so both directories require free space on a writable root filesystem.

| Auxiliary banks | Shared pages in automatic mode | Capacity |
| ---: | ---: | ---: |
| 1 | 23 | 11.5 KiB |
| 16 | 279 | 139.5 KiB |
| 32 | 791 | 395.5 KiB |
| 64 | 2,039 | 1,019.5 KiB |

When the pool fills, a write to `/ram` can be short or fail. A file in `/tmp` can continue growing on V7. One file can therefore span RAM and disk. The first `mount -a` at boot cleans both directories. Later invocations preserve files created during the session.

### Devices and ProDOS

`/dev` is a V7 directory whose contents are supplied by the device drivers. It includes `console`, `null`, available disks from `hd1` through `hd9` and Disk II drives. For example, `/dev/fds6d2` identifies drive 2 on the controller in slot 6. Controller detection does not establish that media is present or readable.

```sh
mkdir /pro
mount -t prodos -o rw /dev/hd2 /pro
ls -la /pro
df -h
```

ProDOS supports `write`, `append` and copying to a new file. The first two commands add a ProDOS carriage return. `cp` preserves the original bytes. To edit a document, copy it to `/tmp` and copy the result back under a new name. Direct editing, shell redirection, `mkdir`, `rm` and `mv` remain unsupported on ProDOS. The physical Disk II driver is read-only.

## Native toolchain

### Executable format

The 65C02 `a.out` header contains eight little-endian 16-bit words. In order, they hold the octal magic `0407`, code size, data size, BSS size, symbol table size, entry point, relocation field and flags. The format is specific to the 265BSD ABI.

| Flag | Loader action |
| --- | --- |
| `A_PROC` | Create a BRK process context |
| `A_RELOC` | Apply relocations before execution |
| `A_CALL` | Call the command through the kernel service table |
| `A_CALL + A_BANKED` | Install a resident runtime and load code into RAMWorks |
| `A_NET` or `A_SHELL` | Select network or shell services |
| `A_VM` | Load the runtime for the older `c4` compiler |

A banked executable reserves `$8000–$8FFF` for the runtime, shared variables and entry points. The active code module occupies up to 12 KiB at `$9000–$BFFF`. Some passes reserve part of that window for buffers. The executable on disk can be much larger than the active module.

### K&R C and PCC

`/bin/cc` and `/bin/pcc` are hard links to the same executable. PCC generates native 65C02 instructions. The older compiler remains available as `/bin/c4`.

A K&R function definition lists parameter names first and declares their types before the function body. Save this example as `twice.c`.

```c
#include <stdio.h>

twice(n)
int n;
{
    return n + n;
}

main()
{
    printf("%d\n", twice(21));
    return 0;
}
```

Run `cc -o twice twice.c`, then `./twice`. The expected output is `42`. Use `-E` to inspect preprocessed source, `-S` for assembly or `-c` for a relocatable object.

### Compiler passes

| Program | Responsibility |
| --- | --- |
| `pcc` | Driver, options, macros and include handling |
| `pcc1` | Compact parser with 8-bit syntax tree indices |
| `pcc16` | Restart parsing with 16-bit indices when the compact tree overflows |
| `pccpack` | Split a large tree into units the compact generator can process |
| `pccx` | Resolve labels and `goto` and handle selected initializer lists |
| `pccw` | Lower wide integer and floating-point operations to runtime calls |
| `pcc2` | Emit assembly from compact trees |
| `pccg16` | Generate directly from a paged tree when packing is insufficient |

Small programs take the compact path. The driver invokes the other passes as required.

The preprocessor stores eight 16-byte include records starting at `$0E00`. Each record keeps the parent filename, resume offset and conditional state. The driver reuses the input buffer and reopens the parent file on return. This limits nesting to eight files including the main source and leaves hardware stack space for disk access.

Preprocessed text and tree nodes occupy logical 512-byte pages. The first pages use `$4000–$5FFF` in auxiliary banks 1–4. Later pages use available space at `$A000–$BFFF`. Only the overflow goes to `/tmp/.pcc.i`. Logical page numbers are independent of physical bank selectors.

### ABI and linking

A `char` occupies one byte. An `int` or pointer occupies two, `long` and `float` four, and `double` eight. Ordinary calls pass the first argument in A and X and the remaining arguments on the stack. A and X also carry the low word of the result. Wider results extend into zero page starting at `$32`. Calls with wide parameters require a known signature.

`as` produces relocatable objects. `ld` links ordinary executables. For larger programs, `osplit` cuts an object at global symbol boundaries. An individual function must still fit its code window. `bld` reads a `.gl` layout file, assigns shared globals a single address and emits call trampolines.

A trampoline records the caller's module and return address, loads the target module and restores the caller on return. Selected recursive functions use the same path even for local calls. The runtime can save the hardware stack page in RAMWorks. Such calls must avoid pointers into a suspended stack frame.

`bankcore` supports 63 call frames and `bankparse` supports 32. The stack-saving mechanism allows 20 nested snapshots. These limits are separate from the number of process slots.

Generated assembly can exceed 64 KiB. When appending with `write(ino, size(ino), buffer, n)`, the ABI adapter preserves the high word of the file size. The assembly file for `pccg16` reached 197,289 bytes during the self-build.

### Self-hosting

The initial cross-build uses `pcc65/crossdecl.py` to prepare temporary declarations for cc65. The sources installed on the V7 filesystem retain K&R syntax.

For 0.25.2 the cross-built seed produced eight guest-built programs.
Those programs rebuilt themselves byte for byte, including headers,
trampolines and padding. Both V7 images retained the hard link between
`cc` and `pcc`. See [PCC validation](PCC-0252.md) for hashes and tests.

The compact parser uses an 11,200-byte split limit so that the parser loop
and its private grammar tables share the final module. The extended parser
splits its first module below $BC00 to keep both source pages accessible.
The bank runtime passes X=3 for RAMRD or X=5 for RAMWRT before each
call to $D040. The copy loop consumes X.

The self-build covers the eight programs listed above. It uses existing copies of `as`, `osplit`, `bld`, libraries and grammar tables. It does not rebuild the entire operating system. The comparison logs are in `tests/second-current/compare.log` and `tests/third-current/compare.log`.

## K&R compatibility

**24 of 24 original tests passed** with the guest compiler, assembler and
linker. Each test compiled and ran on a fresh V7 image using Apple2js
with 64 auxiliary banks. Run `python3 tests/kr-current/run.py "$deps" --full-copy`
from the repository root. The test runner checks the actual program output.

| Passing cases | Behavior checked |
| --- | --- |
| `arguments`, `register`, `recursion`, `functionptr` | Mixed K&R arguments, a register parameter, recursive factorial and an indirect call |
| `global`, `index`, `matrix`, `initarray` | Global state, indexed pointer access, a two-dimensional array and inferred array length |
| `unsigned`, `long`, `float`, `double` | Selected arithmetic and precision checks, including adding one to 16,777,216 in double precision |
| `union`, `bitfield` | Reading individual bytes of a word and updating packed fields |
| `goto`, `switch`, `shortcircuit`, `macro` | Branches, fall-through, conditional evaluation and macro expansion |
| `enum` | Explicit integer literals and subsequent enumerator values |
| `structcopy` | Copying a packed record of the same type |
| `distance`, `pointer` | Pointer subtraction in elements |
| `static`, `persist` | Local static storage across calls |

The shift and reduce indices for each LR state share a pair of words in
the final three pages of /lib/pcc.tbl. The parser reads them through V7,
caching them in a separate auxiliary bank when available. The compiler
and grammar file must be built together. Enumeration constants share
the alias table. General enum constant expressions are not covered.
Passing the suite does not establish full K&R language conformance.

Floating-point arithmetic targets normal finite values and zero. The runtime truncates the mantissa and does not guarantee correct rounding or support for subnormals, infinities and NaNs. `printf` lacks `%f` and `%ld`. Simple typedefs share 16 entries. Complex declarations, nested scope and indirect calls with wide arguments remain incompletely covered.

The individual sources and execution logs are in `tests/kr-current/`. The compiler source checks in `tests/kr_source.py` serve a different purpose. They check declaration style, not program behavior.
## Multi-bank programs in 0.25

### Scheduled banked programs (MP1)

The scheduler and execve accept 0407 images with A_MULTI | A_PROC
(1025). Each has 4096 resident bytes at $8000-$8FFF and one replaceable
2048-byte instruction window at $9000-$97FF. The cc65 software stack
starts below $9B00. The next 512 bytes hold the private environment.
The header stores 4096 in codeSize, 512 in bss, zero in data and syms,
and the size of the concatenated code banks in reloc. The 16-bit field
allows 1 to 31 complete banks. Launch supplies the inode at $8006.
Keep the backing executable installed and unchanged while it is running.

BRK 81 takes a zero-based bank in $9F04 and returns 0 or 255. The kernel
checks the executable header, permissions and bank range, then reads into
overlay scratch. It replaces the active window only after a complete read.
A bank call must pass through resident code. bin-src/mp/call.h restores
the previous bank before returning, including for nested callbacks.
Mutable globals belong in the resident part. Replacing a bank discards
writes to the window. A bare function pointer cannot identify a bank.

The existing 8 KiB snapshot includes the active window, registers, stack
and globals. fork copies this state. Process switches use the scheduler's
usual AUX slots or swap. Code comes through the V7 cache, with no fixed
RAMWorks minimum. The foreground MB1 ABI retains its 16 KiB Xapi layout.
It cannot run as an MP1 process because its upper half overlaps PROC.
The C packer emits resident entry stubs and ZP gates for MP sections.
The kernel advertises a private process bank at $9F0E. The loader
installs the validated window there once per mpmap. The active code
runs at $9000 in AUX, while globals and stacks stay in main memory.
A forked child reinstalls the inherited window in its own frame.
Without a private bank the gates execute from main memory. Legacy
assembly and prebuilt objects keep their original mapping contract.
GNU Bash uses the larger resident supervisor described above.

Cross-build the supplied test from the project root.

    python3 bin-src/mp/build.py --banks 3 -o mpcheck bin-src/mp/probe.c

Run the following checks on the host with the Apple2js dependencies.

    python3 tests/mp-current.py DEPS 1
    python3 tests/mp-current.py DEPS 64

The private test disk includes a truncated bank. A rejected execve must
preserve the caller. A separate child replaces itself with mpcheck,
receives an explicit environment and exits with status 17.

### Foreground banked programs (MB1)

Cross-compile on the host. Both code and data run on the 65C02 without a
host service. The 0407 flag A_MULTI (1024) combines with A_CALL (4).
The loader checks the available AUX bank count before calling the
bootstrap. The 12 KiB resident region at $8000-$AFFF holds the runtime,
shared globals, ordinary functions and buffers. A 4 KiB staging
window occupies $B000-$BFFF. The first ten bytes hold a JMP, MB1, the
minimum AUX count, the code cache frame count and the executable inode
supplied at launch. A module count and optional pack stem follow.

Use x80/multi/mbtest.c as a complete example. From the project root run

    python3 x80/multi/mbuild.py --modules 2 --data-kib 16 -o example x80/multi/mbtest.c
    python3 x80/multi/install.py 265bsd-025.po example example.po
    python3 tools/fsck.py example.po

Boot example.po and run example. The installer creates a new disk file.
The build accepts multiple C and ca65 files. Split large builds into
translation units to stay below ca65's per-object segment limit.

Declare mbmain(int argc, char **argv) as the resident entry. Put banked
functions in MB0, MB1 and so on with cc65 code-name pragmas. Each has
the signature unsigned function(unsigned argument). Call across modules
through mbcall(module, function, argument). Pair each callback address
with its module ID. A bare address cannot identify the active window.
Keep interrupt handlers, shared state and long-lived pointer targets
resident. Do not retain near pointers into a replaceable window or jump
across a gate with longjmp. Each successful nested call restores its
parent by ID. The runtime rejects calls beyond depth 12 and sets a sticky
mberror flag. The hardware stack and C stack can impose tighter limits.

Each cache or data frame uses $1000-$1FFF of a detected AUX bank.
Logical banks 0, 1 and 8 are excluded. This leaves 61 frames with 64 AUX
banks. Only this slice is available to MB1. Other regions hold task images,
filesystems, caches and kernel scratch. There is one foreground owner.
The C packer links module bodies at $1000. A cache hit selects the
existing AUX frame. The processor fetches code there, with main ZP,
stack and writes. The shared ZP gate at $40-$5F handles reads and
resident calls. IRQs are masked during direct execution. Handwritten
assembly must observe this ABI. Long loops should return to resident
code periodically.

By default the loader reserves the minimum data budget and uses spare
frames for code, up to the number of modules. One code frame suffices
for nested calls. Use --cache N to request a fixed cache size. Cache
misses load 4096 bytes from V7. Replacement is round-robin. The runtime
can address up to 1024 modules. Up to 12 are appended to the executable.
Larger builds place eight modules per file under /lib. Preflight checks
all pack sizes. A read failure unwinds to the bootstrap. The test with 257
modules uses two live functions and padding to exercise wide IDs and
return across packs. It is not a 1 MiB application benchmark.

The --data-kib argument sets the minimum data capacity. All remaining
frames are available to mballoc. mbfreebytes reports unassigned bytes.
mbptr is a 32-bit reference with an 8-bit object tag and a 24-bit offset.
Add byte offsets and use mbread or mbwrite. They return 1 on success,
0 on a bounds or tag error. mbfree accepts only a base reference.
mbcalloc validates the product before allocating. mbrealloc links or
releases frames in place and preserves the old object on failure.
mbsize returns the logical byte count. mbmove checks both ranges before
copying in 128-byte chunks, backwards when needed for overlap.
There are 16 live objects. Allocation rounds up to 4096 bytes and reads
of unwritten pages return zero. Generation tags wrap after repeated reuse.
This API cannot protect unchecked near pointers on a machine without an MMU.

Scheduled PCC programs use xmallocram(low,high) from xmem.h through
BRK 70 operation 11. It uses the process-private xmalloc pool in 8 KiB
extents and fails atomically if there is insufficient RAM. Use xread,
xwrite, xram and xfree. Ordinary xmalloc retains its swap fallback.
The MB1 code loader is for foreground commands. It does not convert an
existing A_PROC binary or automatically widen C pointers.

## Reproducible disk images

Run `sh tests/reproducible.sh` from the repository root with the same
cc65 toolchain and environment for both builds. The test compares every
byte of the two V7 images and prints their SHA-256 digests.

The disk builder normalizes the ar65 member dates, ca65 assembly times
and source file modification times in the installed /lib/libx80.a.
The default epoch is 1767225600 (2026-01-01 UTC). Set SOURCE_DATE_EPOCH
to the same unsigned 32-bit Unix time for both builds to override it.
The normalizer accepts ar65 format 13 and ca65 object format 17 and
rejects unrecognized layouts. Host linker inputs remain unchanged.

## 0.25.1 native PCC validation (historical)

The distributed compiler ran the 24 original programs in separate Apple2js
sessions on both memory configurations. Each session compiled, assembled,
linked and executed a program from a fresh disk copy and checked for KROK.
The compiler binaries were cross-built. The earlier eight-pass self-build
comparison is historical and was not repeated for this release.

| Configuration | Passed | Log |
| --- | ---: | --- |
| 128 KiB | 24/24 | [Base system](../tests/kr-current/results-128.log) |
| 4 MiB RAMWorks | 24/24 | [Expanded system](../tests/kr-current/results.log) |
| 4 MiB RAMWorks, additional cases | 4/4 | [Extra tests](../tests/kr-extra/results.log) |

The additional cases exercise negative pointer differences, independently
initialized static variables, hexadecimal enumerators and odd-sized records.

```sh
python3 tests/kr-current/run.py "$deps" --banks 1 --full-copy
python3 tests/kr-current/run.py "$deps" --banks 64 --full-copy
python3 tests/kr-current/run.py "$deps" --cases-dir tests/kr-extra --full-copy
```
