# GNU Bash 2.05b for 265BSD

The cross-build uses the original GNU archive in contrib. The interactive
loop, Readline, parser, expansion, builtins and jobs run on the 65C02.
The host generates tables and compiles the program. It is not involved
in command evaluation. The boot shell is still /bin/sh. The inode shared
by /bin/bash and /bin/bash-1.14.7 belongs to the earlier port.

## Build and verification

Run these commands in a scratch checkout with cc65 2.19, Python 3.12,
a host C compiler, Node and the Apple2js dependencies used by the tests.

    sh rebuild.sh
    cp rebuilt.po 265bsd-025.po
    sh bash/gnu/check.sh /path/to/deps

The build checks the archive digest before extracting to a private tree.
build.py drives mksyntax and mkbuiltins. convert.py applies the target
changes there, leaving the tarball intact. The V7 image includes 71 help
files in /usr/lib/b205. The original COPYING is inside the archive.

link.py --audit checks symbol resolution only. --layout produces a flat
address-space test for the CPU harness. --aux --direct builds the MP1
image. Its linker checks every callback against the map, including the
page containing main. The CPU harness traps system calls and tests the
compiler and GNU engine in isolation. tests/gnu-aux.py instead boots a
private copy of the complete system with the real kernel and V7 disk.
GNU_CASE selects interactive, external, array, pipe, jobs or echo.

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
cc65 library pages and seven callback/parser table pages. Runtime code
uses the copy path. The parser and callbacks read aligned words directly
from the selected code bank after the first page load. The linker emits
the offset of each table page. A callback reads both its target bank and
address before changing the current module. A selector write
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
