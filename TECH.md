# 265BSD technical notes

**Release 0.17.4 · Apple //e Enhanced · 65C02**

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

On a 128 KiB machine, auxiliary bank 0 can temporarily hold a process in the space used by `vi` for undo. Opening the editor may move that context to disk. A large synchronous command that yields can require 34 blocks to preserve its working state. With at least three auxiliary banks, the kernel can borrow the shell cache for this operation.

`fork()` copies the parent's state and shares open-file descriptions. If the child runs in the next slot, it can reuse the current image after the parent has been saved. `exec()` replaces the image. `waitpid()` collects a child's exit status. Pending signals are handled as the process resumes.

The shell manages one shared job group. Use `jobs` or `ps aux` to find the current PID before issuing `kill -STOP PID` or `kill -CONT PID`. Even short-lived commands can consume PIDs.

### Console and pipes

The 80-column display interleaves characters from main and auxiliary text memory. The console uses `80STORE` and `PAGE2` while scrolling. A detected Super Serial Card provides a serial console path.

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
| Mockingboard, first 6522 VIA | 128 Hz | 8 ticks, 62.5 ms | Reserves Timer 1 on the first VIA |
| ThunderClock Plus | 64 Hz | 4 ticks, 62.5 ms | Depends on card configuration and IRQ delivery |
| AppleMouse II Interface Card | 60 or 50 Hz | 4 ticks at 60 Hz, 3 at 50 Hz | Follows video refresh and requires a controller handshake |
| TimeMaster II H.O. | 1,024 Hz | 64 ticks, 62.5 ms | Higher interrupt overhead for a similar quantum |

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

### Temporary storage

`/ram` and `/tmp` share a pool of 512-byte pages. V7 retains their directories, inodes and indirect blocks. It also reserves a disk block for each RAM-backed block, so both directories require free space on a writable root filesystem.

| Auxiliary banks | Shared pages in automatic mode | Capacity |
| ---: | ---: | ---: |
| 1 | 31 | 15.5 KiB |
| 16 | 287 | 143.5 KiB |
| 32 | 799 | 399.5 KiB |
| 64 | 2,047 | 1,023.5 KiB |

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

The first native toolchain rebuilt all eight PCC programs. The resulting binaries matched reference objects linked with the same bank runtime. A further build using those eight executables reproduced every installed executable byte for byte, including headers, trampolines and banked code. The comparison also checked the hard link between `cc` and `pcc`.

The self-build covers the eight programs listed above. It uses existing copies of `as`, `osplit`, `bld`, libraries and grammar tables. It does not rebuild the entire operating system. The comparison logs are in `tests/second-current/compare.log` and `tests/third-current/compare.log`.

## K&R compatibility

**18 of 24 tests passed.** Two programs failed to compile and four compiled but produced incorrect results. All six failures were reproduced with both the bootstrap and self-built compilers. Several cases exercise related behavior, so the count is neither a language coverage percentage nor a count of independent bugs.

| Passing cases | Behavior checked |
| --- | --- |
| `arguments`, `register`, `recursion`, `functionptr` | Mixed K&R arguments, a register parameter, recursive factorial and an indirect call |
| `global`, `index`, `matrix`, `initarray` | Global state, indexed pointer access, a two-dimensional array and inferred array length |
| `unsigned`, `long`, `float`, `double` | Selected arithmetic and precision checks, including adding one to 16,777,216 in double precision |
| `union`, `bitfield` | Reading individual bytes of a word and updating packed fields |
| `goto`, `switch`, `shortcircuit`, `macro` | Branches, fall-through, conditional evaluation and macro expansion |

| Failing cases | Expected | Observed |
| --- | --- | --- |
| `enum` | Accept an explicit enumerator value | `pcc: syntax`. This case probes an extension to the original dialect. |
| `structcopy` | Assign one structure to another of the same type | `pcc: array store` |
| `distance`, `pointer` | For an `int *p` within one array, `(p+3)-p` equals 3 | The isolated test printed −496. Indexed access passed separately. |
| `static`, `persist` | Two calls increment a local static counter to 1 and 2 | The diagnostic case printed −771 and −1285. The global counter passed. |

The incorrect numbers are observations from specific binaries. Code targeting this release can use explicit integer indices, file-scope counters and field-by-field copies.

Floating-point arithmetic targets normal finite values and zero. The runtime truncates the mantissa and does not guarantee correct rounding or support for subnormals, infinities and NaNs. `printf` lacks `%f` and `%ld`. Simple typedefs share 16 entries. Complex declarations, nested scope and indirect calls with wide arguments remain incompletely covered.

The individual sources and execution logs are in `tests/kr-current/`. The compiler source checks in `tests/kr_source.py` serve a different purpose. They check declaration style, not program behavior.
