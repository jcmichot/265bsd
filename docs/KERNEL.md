# Kernel and hardware

## System limits

|Resource           | Current limit                                                                     |
|-------------------|----------------------------------------------------------------------------------|
|Address space      |64 KiB visible at a time                                                          |
|Physical RAM       |64 KiB main plus 1–64 auxiliary banks of 64 KiB each                              |
|Scheduled processes|4–64 slots, user PIDs 8–254                                                       |
|BRK process image  |7,680 bytes for code, data and BSS, plus 512 bytes for context                    |
|Synchronous command|16 KiB classic or 20 KiB extended window                                          |
|Open files         |8 descriptors per process, 31 shared open-file entries including 2 for the console|
|Storage            |V7 root plus 16 shared slots for secondary disks and read-only network mounts     |
|V7 inodes          |8,192 on the supplied root, up to 1,016 per writable secondary volume             |

The minimum configuration uses 64 KiB of main RAM and one 64 KiB auxiliary bank\.

## Boot and initialization

For MAME, run `./mame-run.sh` from the extracted tree. Keep the matching
`tools/mame/block.lua` with the boot disk. The launcher creates a writable
copy on first use and reuses it on subsequent starts. The shell opens after
authentication and displays the contents of `/etc/motd`.



Boot a writable copy of the reference disk image\. Escape skips the DHGR logo\. Keep `/etc/bootlogo.rle` on its original blocks. The MAME launcher creates a temporary BOOTi disk from the working image\.

The boot loader reads 45 sectors of kernel code and data into main RAM\. The kernel identifies the boot controller, probes memory and expansion slots, selects a timer and checks the V7 superblock and root directory\. The boot banner is followed by the hardware inventory from `cards`\.

The kernel writes boot records to `/var/log/messages`\. Each boot starts with a `***BOOT***` marker\. `dmesg` reads the file from disk\. A valid calendar clock is required for wall\-clock timestamps\.

At startup, `/etc/rc` runs `mount -a`, initializes temporary storage with `/bin/tmpboot`, then applies the network policy with `/bin/dhcp -r`\. The welcome message lives in `/etc/motd`\.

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

## Console login

After /etc/rc, getty starts login on the console\. Use root/root or demo/demo\.
Change both passwords with passwd\. The shell uses the account identity\.
Leaving the outer shell returns to login\. See [UID and GID](TECH.md#user-and-group-ids)\.
See [Console login](TECH.md#console-login) for the V7 APIs, su semantics, local
verifier format, and recovery procedure\.

## Memory

The 65C02 is an 8\-bit CPU with a 16\-bit address bus\. Apple II soft switches select which memory responds to a read or write\. The CPU can read from auxiliary RAM and write to main RAM at the same address\. RAMWorks extends this mechanism by selecting one of several auxiliary banks\.

### Bank discovery

The kernel writes a distinct signature through each of 64 possible selectors at `$C073`\. It then reads the signatures back from code running in the Language Card\. If two selectors address the same physical memory, the second signature overwrites the first\. The resulting `bankmap` lists distinct banks and reserves auxiliary bank 0 for video and shared buffers\.

### Address map

|Address      |Use                                                              |
|-------------|-----------------------------------------------------------------|
|`$0000–$00FF`|Zero page, runtime registers and pointers                        |
|`$0100–$01FF`|256-byte hardware stack for calls, saved registers and interrupts|
|`$0400–$07FF`|Text page in main and auxiliary RAM                              |
|`$0800–$087F`|Resident overlay gate after boot                                 |
|From `$1000` |Resident kernel in main RAM                                      |
|`$6000–$7FFF`|Saved process context in an assigned auxiliary bank              |
|`$8000–$9FFF`|BRK process window, including its final 512-byte context block   |
|`$8000–$BFFF`|Alternative window for synchronous commands and overlays         |
|`$C000–$CFFF`|I/O, soft switches and slot ROMs                                 |
|`$D000–$FFFF`|System ROM or Language Card RAM, depending on switch state       |

Overlapping ranges reflect different mappings and execution modes\. For example, the scheduler loads its `PROC` overlay at `$A000–$BFFF`\. A synchronous command can reuse that area once the scheduler has returned\. The linker configuration in `kernel-src/bsd.cfg` defines these windows\. There is no hardware memory protection between processes\.

## Processes

### Slots, PIDs and parentage

The scheduler sets its capacity to `min(64, max(4, auxiliary_bank_count))`\. The four\-slot minimum relies on disk swap when RAM is scarce\. A slot identifies an entry in the kernel table\. Its PID identifies the current occupant\.

|PID  |Owner                                     |
|-----|------------------------------------------|
|0    |Kernel                                    |
|1    |`init`                                    |
|2–7  |Reserved for system tasks                 |
|8–254|Console shell and scheduled user processes|

The allocator wraps from 254 to 8 and skips live PIDs\. `init` adopts orphaned children and restarts the console shell with a new PID when the session ends\. It shares the kernel stack with the console shell\. There is no separate `/etc/init` executable or `getty`/`login` chain\.

### Execution modes

**BRK processes** have a PID, file descriptors and a resumable context\. They enter the kernel through the 65C02 `BRK` instruction\. Examples include `cat`, `echo`, `sleep` and `wc`\.

**Synchronous commands** use the `A_CALL` interface\. The loader uses a 16 or 20 KiB window\. Commands such as `vi`, `ls` and `find` yield at selected points\. Other commands, including compiler passes, can occupy the CPU until they return\. A periodic IRQ does not make every command independently schedulable\.

### Context switching

Eligible relocatable processes can run directly from a selected auxiliary bank in cooperative mode\. With IRQ scheduling enabled, the kernel saves and restores process images in 512\-byte blocks\. It uses auxiliary RAM first, then the reserved disk swap area\. Swap counters therefore include transfers that never reached the disk\.

On a 128 KiB machine, auxiliary bank 0 can temporarily hold a process in the space used by `ed` for undo\. Opening the editor may move that context to disk\. A large synchronous command that yields can require 34 blocks to preserve its working state\. With at least three auxiliary banks, the kernel can borrow the shell cache for this operation\.

`fork()` copies the parent’s state and shares open\-file descriptions\. If the child runs in the next slot, it can reuse the current image after the parent has been saved\. `exec()` replaces the image\. `waitpid()` collects a child’s exit status\. Pending signals are handled as the process resumes\.

Use jobs to identify each process group\. Short commands also consume PIDs\.

### Console and pipes

The 80\-column display interleaves characters from main and auxiliary text memory\. The console uses `80STORE` and `PAGE2` while scrolling\. Apple80 remains the boot console\. All drivers share one console and the Apple keyboard\. There are no independent remote sessions\.

The loader reserves four 512\-byte blocks in AUX0 at $8800–$8FFF, outside the temporary file pool\. The Language Card entry at $D0D0 saves the processor flags, disables IRQs, selects bank zero and enables RAMRD for the driver\. It restores main reads and flags on return\. Apple80 keeps its local fast path\. Driver state occupies $E062–$E06F\. The linker bounds the adjacent shell storage\.

- **UltraTerm** uses the Videx ROM signature $38, $18, $01, $87 at slot offsets 5, 7, 11 and 12\. The probe temporarily exposes the slot 3 ROM when necessary\. It skips the boot slot\. Only `console ultraterm` programs the CRTC and switches video\. The experimental mode uses 132 visible cells per row, 24 rows, a 4 KiB circular screen and the $CC00 page window\. ROM variants with a different signature will not match\.
- **Serial** uses an SSC at 9600 8N1 with a VT100\-compatible peer\. Supply columns and rows together\. Defaults are 80 and 24\. Supported ranges are 40–132 columns and 12–60 rows\.
- **Telnet** uses W5100 socket 3\. First configure the interface, for example `ifconfig 192.0.2.65 255.255.255.0 192.0.2.1`\. Then run `console telnet 192.0.2.10 2323 100 30` with the actual address and port of a trusted terminal peer\. The Apple opens the connection and the peer controls the shell\. This requires a terminal peer, not a remote login server\. The connection is cleartext and unauthenticated\. Use an isolated network\. The driver accepts Telnet NAWS within the same limits as serial and falls back to Apple80 on disconnect\. Only the W5100 supports this console\. Socket polling and SEND completion can delay interrupts\. The existing `telnet` client and `telnetd` command are separate\.

Two compatible BRK processes can stream through a 128\-byte ring buffer\. In `cat file | wc -c`, the producer waits when the buffer fills and the consumer waits when it empties\. The buffer size does not limit the total stream length\.

Some longer pipelines, redirections and synchronous commands require an intermediate file or buffer\. The shell keeps up to 768 bytes in RAM\. Beyond that threshold it retains 256 bytes in RAM and uses up to 95 swap blocks, for a limit of 48,896 bytes per materialized stage\. Direct paging through `ls -l /bin | less` uses a separate path\. `less` and `more` share an inode\.

## Process services

The shell keeps 24 cells of 48 bytes at $6B00\. Three terminal cells
and the final PATH cell have fixed addresses\. The other cells form a
small arena\. A long binding takes consecutive cells, up to 159 bytes
including its name and equals sign\. Fragmentation and the command line
limit can reduce that maximum\. Export flags live outside the overlay\.
A variable assigned before a command is exported for that command\.
The shell restores the previous bindings afterwards\. Temporary command
environments and parenthesized groups share a snapshot and cannot nest\.
The console reads /etc/hostname when init starts a new session\.

The linker marks native PCC programs using the environment API with
A\_PROC and a 512\-byte BSS reservation\. Code and ordinary data must then
fit in 6912 bytes\. The process owns the strings at $9B00\-$9CFF and a
NULL\-terminated vector at $9DA8\. The limit is 32 bindings and 512 bytes
including terminators\. The heap stops below the strings\. Other native
programs retain their original heap ceiling\. Include stdlib\.h for
getenv, setenv, unsetenv and putenv\. Include unistd\.h for environ and
execve\. putenv copies the binding\. Reacquire pointers after any edit\.

fork copies private bindings\. execve accepts a scheduled 65C02 image
and an explicit environment\. The loader validates the vectors before
replacing the image\. Native arguments after argv&#91;0&#93; are joined with
spaces in the existing 159\-byte argument field\. This ABI cannot preserve
every quoting distinction\. Synchronous A\_CALL commands continue to use
the foreground interface\. They cannot be targets of BRK execve\.

The EXSYS overlay occupies seven disk blocks in slot 7 of the kernel
overlay area\. Its scratch space ends at $B7FF\. On machines with at least
five auxiliary banks, verified preloads use $B200\-$BFFF of logical
bank 3 and the existing PROC snapshot in bank 4\. On smaller systems
the gate reads EXSYS and restores PROC from disk\. No MMU is required\.

A native pipe pair shares a PGID\. fork inherits it and exec preserves
it\. jobs prints PID, PPID, state, PGID and turns\. fg, bg and wait
accept a live member PID\. kill \-TERM \-12 addresses group 12\. Native
waitpid accepts a child PID or \-1 and WNOHANG\. The exit code occupies
the high byte of the status word\. The shell still has one console,
without terminal sessions or a separate tty per job\.

dup2 shares the open file description, including its offset\. mkfifo
creates a V7 node with mode 010644\. Four 128\-byte rings are shared
between anonymous pipes and active FIFOs\. A FIFO keeps its name after
the last close but discards buffered data\. Start the reader first\.
The first empty read waits for a writer\. Opening an endpoint does not
block\. The scheduler retries blocked transfers\. Synchronous commands
use the existing capture and file interfaces\.

## Hardware and timing

`cards` displays the boot inventory\. `cards probe` rescans ROM signatures and network hardware\. It leaves the active disk and timer drivers in place\.

### Calendar clock and scheduler

System time uses UTC\. Run date 202612201530\.00 or date \-s 122015302026\.00
to set 20 December 2026 at 15:30 UTC\. Short BSD forms inherit the
missing fields from the current date\. Without a valid date, supply
the year\. The accepted range is 1970 through 2069 except epoch zero\.
The software correction lasts until reboot\. No card is programmed\.
An IRQ advances time without a calendar\. In polling mode the calendar
supplies elapsed time\. With neither source the time stays fixed\.
New V7 inode timestamps use this clock\. Existing files are not retimed\.

The RTC supplies calendar time\. The scheduler needs a recurring interrupt to regain control from a running BRK process\. A clock can provide a correct date while the system still reports `RTC polling`\.

In automatic mode the kernel tries the following sources in order\. A candidate must deliver three acknowledged interrupts before the kernel accepts it\.

|Source                                                       |Nominal rate|Normal quantum              |Trade-off                                                |
|-------------------------------------------------------------|-----------:|----------------------------|---------------------------------------------------------|
|Phasor (native or compatible) or Mockingboard, first 6522 VIA|128 Hz      |8 ticks, 62.5 ms            |Reserves Timer 1 on the first VIA                        |
|ThunderClock Plus                                            |64 Hz       |4 ticks, 62.5 ms            |Depends on card configuration and IRQ delivery           |
|AppleMouse II Interface Card                                 |60 or 50 Hz |4 ticks at 60 Hz, 3 at 50 Hz|Follows video refresh and requires a controller handshake|
|TimeMaster II H.O.                                           |1,024 Hz    |64 ticks, 62.5 ms           |Higher interrupt overhead for a similar quantum          |

### Phasor and Mockingboard

At boot the kernel checks for two independent 6522 Timer 1 latches\. It saves and restores their values\. The first VIA starts at $Cn00 in compatible mode or $Cn10 in native Phasor mode\. The second starts at $Cn80 in both modes\. Here n is the slot number\. The native probe avoids broadcast writes at $Cn90\. The driver leaves the sound ports and mode switches alone\. The result identifies the register layout\. A compatible card cannot reliably be identified by brand\.

The scheduler programs T1 on VIA 1 in free\-running mode with a latch of 7988\. At 1,022,727 Hz the period is 7,990 cycles\. Eight interrupts form one nominal 62\.5 ms quantum\. The handler checks IFR bit 6 and reads T1CL to acknowledge the timer\. If qualification fails, the driver disables T1 interrupts, restores ACR and tries the next candidate\. The automatic policy can then select another timer or fall back to polling\.

Keep the card in the same mode while the timer is active\. Applications that need T1 should select another event timer at boot\. Echo\+ mode and audio playback are outside this driver\.

A No\-Slot Clock supplies calendar time without occupying an expansion slot\. It cannot provide a scheduler tick\. If a slot clock cannot be read, the kernel also tries the No\-Slot Clock\.

With a working timer, `sleep` and `uptime` can operate without a calendar clock\. With only an RTC, the kernel polls it when control returns to the kernel\. A process looping without a system call can then monopolize the CPU\. Critical kernel sections remain protected during bank switches\.

### Ethernet

At boot, /etc/rc runs dhcp -r. The supplied /etc/rc.conf sets
ifconfig_default="DHCP" for ue0 (W5100), cs0 (CS8900A) and lg0 (LANceGS).
The matching ifconfig_ue0, ifconfig_cs0 or ifconfig_lg0 takes precedence.
NO or an empty value leaves the current configuration and timer alone.
As root, run dhcp -r to reload the file or dhcp to bypass it.

All three cards support DHCP and static IPv4 with a configurable mask,
default gateway and DNS server. Check the address with ifconfig, the
routes with route show and the resolver with dns.

Automatic renewal of finite leases requires a periodic IRQ and an empty
local login or shell prompt. The client tries the server at T1 and
broadcasts at T2. Foreground work can defer service past expiry.
Static assignment cancels renewal. Infinite leases have no timer.

The network probe skips the boot controller and slots already claimed by other drivers\. It first looks for a W5100\. Only if that probe fails does it look for a CS8900A or LANceGS\.

|Hardware                 |Network path                                                                                                                                                                        |
|-------------------------|------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
|Uthernet II, W5100       |Hardware TCP and UDP sockets. Commands include `ifconfig`, DHCP, DNS, Telnet and FTP. SMB2 and NFSv3 support read-only V7 mounts and direct downloads.|
|Uthernet CS8900A and LANceGS|Software IPv4 with routing. FTP GET/PUT, wget over HTTP/FTP, direct NFSv3 and SMB2 downloads and read-only mounts.|
|No card             |Network modules remain unloaded. Local disk and console services remain available.                                                                                                  |
