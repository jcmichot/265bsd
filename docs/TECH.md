# 2.65BSD technical notes — Apple //e Enhanced, 65C02

[Kernel](#kernel-and-system-architecture) · [Compilers](LANGUAGES.md) · [Utilities](#utilities-and-interactive-programs)

## Kernel and system architecture

### System limits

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

### Boot and initialization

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

### Console login

The first command in /etc/rc is `/bin/cards -boot`. It prints a blank line
before the inventory. Interactive `cards` retains its heading.

After /etc/rc, getty starts login on the console\. Use root/root or demo/demo\.
Change both passwords with passwd\. The shell uses the account identity\.
Leaving the outer shell returns to login\. See [UID and GID](#user-and-group-ids)\.
#### Console

The monitor runs /etc/rc once, then /bin/getty and /bin/login on the
selected console. Log in as root with the initial password root. Change
it with /bin/passwd. The Bourne shell starts in / with HOME=/root.
The message of the day appears after authentication. Use exit or Ctrl-D
on an empty Bourne command line to return to login. Bash remains optional.
Inputs for authentication bypass shell history. The password has no echo.

The second account is demo/demo (UID 100, GID 20, supplementary group 100).
Use cd /home/demo after login. V7 checks local permissions. Native code can
access shared memory and raw disks. Use trusted programs only.

* `passwd` and `passwd root` require the old password and two matching
  copies of the new one. Use 1 to 63 printable ASCII characters. A complete
  copy in /etc/ptmp is checked before exchanging V7 inode block maps.
  The two writes are not crash atomic. Keep a backup. After an interrupted
  update, run fsck on a copy before repairing the file or removing ptmp.
* `su [name]` verifies the target password and switches identity. The
  interpreter is shared. Exit restores the previous identity (eight levels).
* /etc/passwd needs seven colon-delimited fields and a final newline.
  /etc/group has name, password marker, gid and a comma-separated list.
  The initial groups are wheel (0, root) and staff (20, primary for demo), users (100, demo).

#### Local verifier

The field is `$pbkdf2-sha256$08$<salt>$<digest>`. The count is two decimal
digits from 08 to 64. Use the 32 lowercase hexadecimal salt characters
as ASCII bytes, without hex decoding them. Derive 32 bytes with
PBKDF2-HMAC-SHA256 and encode them as 64 lowercase hex characters.
This encoding is local to the port. It is incompatible with Unix crypt.
The Python tool `python3 tools/root_entry.py --rounds 16` prompts twice
and prints a replacement root line for a custom image. Replace only the
root line and rebuild. The tool uses a fresh host seed. On the Apple,
passwd derives a new public salt from the previous salt and IRQ counter.
Cloned disks with no timer can follow the same salt sequence.

This work factor is extremely low and only intended for a local retro
demo. Do not reuse a real password. The verifier is readable on disk.
The [OWASP password storage guidance](https://cheatsheetseries.owasp.org/cheatsheets/Password_Storage_Cheat_Sheet.html)
lists 600,000 iterations for PBKDF2-HMAC-SHA256.

#### Native libc

Include pwd.h and grp.h. The V7 layout includes pw_quota and pw_comment.
The PCC data model uses 16-bit integers and pointers. Each family owns a
static result, overwritten on the next call in that family. Enumeration
opens on demand. A lookup resets its cursor before and after the search.

| Database | Functions |
| --- | --- |
| passwd | getpwent, setpwent, endpwent, getpwnam, getpwuid, getpw |
| group | getgrent, setgrent, endgrent, getgrnam, getgrgid |

Lookup returns a null pointer on failure. Supply 256 bytes to getpw,
which returns 0 on success and 1 on failure. Records can occupy 255
bytes excluding LF. IDs range from 0 to 32767. Keep files below 64 KiB
for the X80 cursor. X80 uses VFS calls and the other backends use file
descriptors. The public API covers the V7 readers. There is no general
account editor, group editor, shadow database or supplementary group API.

The implementation follows Research UNIX V7, reviewed in the
[Research-V7 tree](https://github.com/dspinellis/unix-history-repo/tree/Research-V7/usr/src).
The reference files are cmd/init.c, getty.c, login.c, passwd.c, su.c
and libc/stdio/getpwent.c, getpwnam.c, getpwuid.c, getpw.c, getgrent.c,
getgrnam.c and getgrgid.c. See LICENSE-Caldera.txt. The implementation
uses the resident monitor, foreground overlays, console input and local
verifier in place of dial-up speed detection, tty ownership and DES.

### User and group IDs

#### Console groups and passwords

The initial demo user belongs to staff (20) and users (100). Run id.
The plus sign indicates supplementary membership. Only the primary gid
is used when creating files. New login and su sessions scan /etc/group
for exact comma-separated names and remove duplicate gids. Four distinct
supplementary groups fit. Invalid or overflowing membership data refuses
entry. Names fit 11 bytes, absolute home paths 19 bytes, IDs 0 to 32767.
The account shell must be /bin/sh. See TECH.md for the verifier format.

Use passwd without arguments to change the current password. The command
requires the old password and two identical entries of the new password.
Only root may name a different account. Root must also supply that
account's current password. The X80 passwd overlay checks its setuid
mode and temporarily uses uid 0 only for the staged update. It restores
the console uid on success and failure. See TECH.md for recovery notes.

The current group list belongs to the console session. To keep it stable
while tasks run, finish background jobs before su or exit. A nested su
reuses the interpreter. It cannot isolate environment variables or shell
history. After a group file edit, log in again.

#### V7 permissions and kernel interface

Local inode words at offsets 4 and 6 hold uid and gid. Owner mode takes
precedence over the primary and supplementary group class, then other.
The checks cover directory search, data reads and writes, creation,
removal and local executable loading. A denied read can appear as EOF.
Read access is required to load a binary. Permission checks can happen
at transfer time after open.

Use numeric chmod, chown and chgrp on the primary V7 disk. Only root can
set 04000 or 02000. A scheduled executable adopts the inode owner and/or
group as effective IDs. A fork copies all four IDs. The real IDs survive
a set-ID exec. Writes, truncation and ownership changes clear both flags.
The X80 overlay ABI shares the monitor and has no general set-ID entry.
Mode 01000 selects X80 and is reserved. Sticky deletion and umask are
unavailable.

| BRK | Operation | 65C02 convention |
| --- | --- | --- |
| 23 | setuid | 16-bit input at $9f04 |
| 46 | setgid | 16-bit input at $9f04 |
| 24 | getuid | Real low byte in A, high at $9f04, effective word at $9f80 |
| 47 | getgid | As above, four supplementary words from $9f82, unused entries $ffff |

A set call takes a value through 32767 and returns 0 or 255. Effective
root can change both real and effective IDs. Other callers can drop to
their real ID. There is no saved-ID model. BRK stat and fstat report
the local inode's link count and ownership.

### Memory

The 65C02 is an 8\-bit CPU with a 16\-bit address bus\. Apple II soft switches select which memory responds to a read or write\. The CPU can read from auxiliary RAM and write to main RAM at the same address\. RAMWorks extends this mechanism by selecting one of several auxiliary banks\.

#### Bank discovery

The kernel writes a distinct signature through each of 64 possible selectors at `$C073`\. It then reads the signatures back from code running in the Language Card\. If two selectors address the same physical memory, the second signature overwrites the first\. The resulting `bankmap` lists distinct banks and reserves auxiliary bank 0 for video and shared buffers\.

#### Address map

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

### Processes

#### Slots, PIDs and parentage

The scheduler sets its capacity to `min(64, max(4, auxiliary_bank_count))`\. The four\-slot minimum relies on disk swap when RAM is scarce\. A slot identifies an entry in the kernel table\. Its PID identifies the current occupant\.

|PID  |Owner                                     |
|-----|------------------------------------------|
|0    |Kernel                                    |
|1    |`init`                                    |
|2–7  |Reserved for system tasks                 |
|8–254|Console shell and scheduled user processes|

The allocator wraps from 254 to 8 and skips live PIDs\. `init` adopts orphaned children and restarts the console shell with a new PID when the session ends\. It shares the kernel stack with the console shell\. There is no separate `/etc/init` executable or `getty`/`login` chain\.

#### Execution modes

**BRK processes** have a PID, file descriptors and a resumable context\. They enter the kernel through the 65C02 `BRK` instruction\. Examples include `cat`, `echo`, `sleep` and `wc`\.

**Synchronous commands** use the `A_CALL` interface\. The loader uses a 16 or 20 KiB window\. Commands such as `vi`, `ls` and `find` yield at selected points\. Other commands, including compiler passes, can occupy the CPU until they return\. A periodic IRQ does not make every command independently schedulable\.

#### Context switching

Eligible relocatable processes can run directly from a selected auxiliary bank in cooperative mode\. With IRQ scheduling enabled, the kernel saves and restores process images in 512\-byte blocks\. It uses auxiliary RAM first, then the reserved disk swap area\. Swap counters therefore include transfers that never reached the disk\.

On a 128 KiB machine, auxiliary bank 0 can temporarily hold a process in the space used by `ed` for undo\. Opening the editor may move that context to disk\. A large synchronous command that yields can require 34 blocks to preserve its working state\. With at least three auxiliary banks, the kernel can borrow the shell cache for this operation\.

`fork()` copies the parent’s state and shares open\-file descriptions\. If the child runs in the next slot, it can reuse the current image after the parent has been saved\. `exec()` replaces the image\. `waitpid()` collects a child’s exit status\. Pending signals are handled as the process resumes\.

Use jobs to identify each process group\. Short commands also consume PIDs\.

#### Console and pipes

The 80\-column display interleaves characters from main and auxiliary text memory\. The console uses `80STORE` and `PAGE2` while scrolling\. Apple80 remains the boot console\. All drivers share one console and the Apple keyboard\. There are no independent remote sessions\.

The loader reserves four 512\-byte blocks in AUX0 at $8800–$8FFF, outside the temporary file pool\. The Language Card entry at $D0D0 saves the processor flags, disables IRQs, selects bank zero and enables RAMRD for the driver\. It restores main reads and flags on return\. Apple80 keeps its local fast path\. Driver state occupies $E062–$E06F\. The linker bounds the adjacent shell storage\.

- **UltraTerm** uses the Videx ROM signature $38, $18, $01, $87 at slot offsets 5, 7, 11 and 12\. The probe temporarily exposes the slot 3 ROM when necessary\. It skips the boot slot\. Only `console ultraterm` programs the CRTC and switches video\. The experimental mode uses 132 visible cells per row, 24 rows, a 4 KiB circular screen and the $CC00 page window\. ROM variants with a different signature will not match\.
- **Serial** uses an SSC at 9600 8N1 with a VT100\-compatible peer\. Supply columns and rows together\. Defaults are 80 and 24\. Supported ranges are 40–132 columns and 12–60 rows\.
- **Telnet** uses W5100 socket 3\. First configure the interface, for example `ifconfig 192.0.2.65 255.255.255.0 192.0.2.1`\. Then run `console telnet 192.0.2.10 2323 100 30` with the actual address and port of a trusted terminal peer\. The Apple opens the connection and the peer controls the shell\. This requires a terminal peer, not a remote login server\. The connection is cleartext and unauthenticated\. Use an isolated network\. The driver accepts Telnet NAWS within the same limits as serial and falls back to Apple80 on disconnect\. Only the W5100 supports this console\. Socket polling and SEND completion can delay interrupts\. The existing `telnet` client and `telnetd` command are separate\.

Two compatible BRK processes can stream through a 128\-byte ring buffer\. In `cat file | wc -c`, the producer waits when the buffer fills and the consumer waits when it empties\. The buffer size does not limit the total stream length\.

Some longer pipelines, redirections and synchronous commands require an intermediate file or buffer\. The shell keeps up to 768 bytes in RAM\. Beyond that threshold it retains 256 bytes in RAM and uses up to 95 swap blocks, for a limit of 48,896 bytes per materialized stage\. Direct paging through `ls -l /bin | less` uses a separate path\. `less` and `more` share an inode\.

### Process services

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

### X80 console jobs

Press Ctrl-Z while a command runs to save its state. Up to four jobs
can be held at once. Use `jobs`, `bg 1` or `fg %2`. Omitting the
number selects the highest occupied slot. Return to the original
directory and login identity before resuming. While X80 slots are
occupied these console commands select X80 jobs. Otherwise the shell
uses the native process table.

The timer IRQ checks the interrupted PC in the classic and wide command
regions. A stop may wait for a kernel operation or network read to finish.
The console runs background jobs in rotation while the input line is
empty. A pending key hands control back to the shell. Foreground programs
and background programs share the console and hardware.

The disk holds command memory, zero page workspace, hardware and software
stacks, command arguments and descriptor records. Keep the fixed extents
in `/lib/.gate` and `/lib/.ctx0` through `/lib/.ctx3` intact. They
may contain private data after exit. A reboot discards the job table.
Use ordinary file arguments. Shell output redirection inhibits stopping.
Pipelines, interactive devices, shared network sockets and external
overlays are outside the saved context.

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

### Hardware and timing

`cards` displays the boot inventory\. `cards probe` rescans ROM signatures and network hardware\. It leaves the active disk and timer drivers in place\.

#### Calendar clock and scheduler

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

#### Phasor and Mockingboard

At boot the kernel checks for two independent 6522 Timer 1 latches\. It saves and restores their values\. The first VIA starts at $Cn00 in compatible mode or $Cn10 in native Phasor mode\. The second starts at $Cn80 in both modes\. Here n is the slot number\. The native probe avoids broadcast writes at $Cn90\. The driver leaves the sound ports and mode switches alone\. The result identifies the register layout\. A compatible card cannot reliably be identified by brand\.

The scheduler programs T1 on VIA 1 in free\-running mode with a latch of 7988\. At 1,022,727 Hz the period is 7,990 cycles\. Eight interrupts form one nominal 62\.5 ms quantum\. The handler checks IFR bit 6 and reads T1CL to acknowledge the timer\. If qualification fails, the driver disables T1 interrupts, restores ACR and tries the next candidate\. The automatic policy can then select another timer or fall back to polling\.

Keep the card in the same mode while the timer is active\. Applications that need T1 should select another event timer at boot\. Echo\+ mode and audio playback are outside this driver\.

A No\-Slot Clock supplies calendar time without occupying an expansion slot\. It cannot provide a scheduler tick\. If a slot clock cannot be read, the kernel also tries the No\-Slot Clock\.

With a working timer, `sleep` and `uptime` can operate without a calendar clock\. With only an RTC, the kernel polls it when control returns to the kernel\. A process looping without a system call can then monopolize the CPU\. Critical kernel sections remain protected during bank switches\.

#### Ethernet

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

The resident deadline occupies $68DA through $68DC. The client name
uses seven reserved clock bytes at $03D7. Static assignment disarms it.

The network probe skips the boot controller and slots already claimed by other drivers\. It first looks for a W5100\. Only if that probe fails does it look for a CS8900A or LANceGS\.

|Hardware                 |Network path                                                                                                                                                                        |
|-------------------------|------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
|Uthernet II, W5100       |Hardware TCP and UDP sockets. Commands include `ifconfig`, DHCP, DNS, Telnet and FTP. SMB2 and NFSv3 support read-only V7 mounts and direct downloads.|
|Uthernet CS8900A and LANceGS|Software IPv4 with routing. FTP GET/PUT, wget over HTTP/FTP, direct NFSv3 and SMB2 downloads and read-only mounts.|
|No card             |Network modules remain unloaded. Local disk and console services remain available.                                                                                                  |

### Storage

#### Unix V7

The root filesystem caches two successful V7 directory lookups using
the parent inode and all 14 name bytes\. Directory changes invalidate
both results\. A volatile inode cursor skips occupied sectors\. Unlink
commits the final free\-list head and counters together after clearing
the inode\. Each write is verified\. Run fsck after an interrupted write\.

The V7 transfer loop streams whole root blocks for MP1 and uncached
reads\. Partial reads and writes keep the buffered path\. The disk driver
handles unaligned destinations\. For aligned RAMWorks frames the gate
patches four store operands in MAIN before selecting AUX writes\.
MAIN $BA00\-$BBFF stages one frame\. Unaligned tails use the LC copier\.
The editor and copy code must fit below $BA00\.

The root filesystem follows the PDP\-11 V7 layout\. A 512\-byte block holds eight 64\-byte inodes or 32 directory entries\. Each directory entry contains a two\-byte inode number and a 14\-byte name\. Tools reading 32\-bit file sizes must account for PDP\-11 word order\.

The first ten data blocks are addressed directly, covering 5 KiB\. Larger files use single, double and triple indirection, with 128 addresses per indirect block\. The direct\-mapped cache has 32 entries on the base machine and up to 128 with RAMWorks\.

Writes are synchronous\. The disk driver reads back each written block and compares it with the original buffer\. This catches a controller that acknowledges a write without storing it\. A multi\-block update can still be interrupted\. V7 has no journal\.

#### Secondary mounts

Each mount associates a device and filesystem type with an existing directory\. A secondary handle uses four bits for the mount slot and ten for the local inode number\. The largest whole number of eight\-inode blocks that fits is 127, giving `newfs` a limit of 1,016 inodes\.

During a secondary write, the kernel temporarily uses the shared superblock buffer for the selected volume\. It restores the root context afterward\. If verification fails, the affected secondary volume becomes read\-only\. Other volumes remain writable\.

For an existing, writable V7 disk, create the mount point if needed and mount it explicitly in read/write mode\.

```sh
mkdir /home
mount -t v7 -o rw /dev/hd3 /home
write /home/test hello
cat /home/test
df -i
```

To mount it at boot, add the following entry to `/etc/fstab`\.

```text
/dev/hd3 /home v7 rw 0 0
```

Secondary mounts default to read\-only\. If `fstab` has no secondary entries, `mount -a` can restore mounts recorded in `/etc/mtab`\. The last two `fstab` fields are accepted but ignored\. The built\-in `fsck` checks the root filesystem only\.

#### SMB2 and NFSv3 mounts

Use a writable V7 boot disk and any supported card. The two examples
below use different servers on a trusted network. Create the local
directories once, then mount from outside those directories.

```sh
dhcp
mkdir /smb
mkdir /nfs
mount -t smbxfs -o ro,guest //192.0.2.10/public /smb
mount -t nfs -o ro 192.0.2.11:892/export /nfs
ls -la /smb
cd /nfs/sub
cat hello
cd /
cp /smb/note /copy
umount /nfs
umount /smb
```

The mount helper scans the remote directory tree breadth first.
`netindex` builds V7 directories, inodes and block maps and then publishes
the root in the secondary mount table. Types 5 and 6 select SMB and NFS.
Ordinary lookup, stat, open, seek and read use the same local metadata.
The kernel rejects writes to both types. `df` prints dashes for unknown
server capacity. Neither type is replayed by `mount -a`. Leave the mounted
tree before calling `umount` with its local path.

The disk space reserved for each secondary slot holds 336 sectors.

|Sector range|Contents|
|---|---|
|0-15, 16-31|V7 inodes and relative paths|
|32-138|Directory records and indirect block tables|
|139|Mount parameters and file map|
|140-171, 172-203|Protocol reader and saved foreground program|
|208-335|One 64 KiB data window|

On a miss the kernel saves the caller, loads the network reader and
restores the command after the transfer. NFS fills up to 64 KiB and
SMB fills an aligned 8 KiB portion of the same disk area. Directory
lookups are demand-driven. See [NET.md](NET.md) for path limits,
cache behavior and SMB diagnostics. Unmounting leaves cached data
and saved program pages on disk.

SMB negotiates the dialect over TCP port 445. It uses anonymous
NTLMSSP without SPNEGO or passwords and accepts guest or null sessions.
Servers requiring signing or encryption are incompatible. NFS uses
MOUNT v3 on the specified UDP port and NFSv3 on UDP 2049, with source
port 900 and AUTH_SYS UID and GID 65534. The mount forms
`192.0.2.11:892/export` and `192.0.2.11:892:/export` both select
mountd port 892. The short form `192.0.2.11:/export` uses port 20048.
Failed UDP requests are not retried. Use both protocols only for public files on a trusted network.

#### Temporary storage

When /bin/tmpboot mounts a RAMWorks volume on /tmp, the volume has
its own superblock, inode table and free list. Both file contents and
metadata reside in RAM. The root disk supplies no backing blocks.
When the volume fills, writes can be short or fail.

Use df /tmp to check free blocks and df -i /tmp to check free inodes.
The sticky bit allows users to share the directory while protecting
each user's files against removal by other unprivileged users.

Without a dedicated RAMWorks volume, /tmp remains on the root filesystem.
The /ram directory uses a separate storage policy. Do not rely on either
directory for persistent data. The boot sequence clears temporary files.
Running mount -a again during the session preserves files already created.

#### Devices and ProDOS

`/dev` is a V7 directory whose contents are supplied by the device drivers\. It includes `console`, `null`, available disks from `hd1` through `hd9` and Disk II drives\. For example, `/dev/fds6d2` identifies drive 2 on the controller in slot 6\. Controller detection does not establish that media is present or readable\.

```sh
mkdir /pro
mount -t prodos -o rw /dev/hd2 /pro
ls -la /pro
df -h
```

ProDOS supports `write`, `append` and copying to a new file\. The first two commands add a ProDOS carriage return\. `cp` preserves the original bytes\. To edit a document, copy it to `/tmp` and copy the result back under a new name\. Direct editing, shell redirection, `mkdir`, `rm` and `mv` remain unsupported on ProDOS\. The physical Disk II driver is read\-only\.

### Disk II

The system probes standard sixteen-sector controllers outside the boot slot.
Each controller exposes two drives. The slot and drive numbers determine
the device name even if a drive is empty. Insert a ProDOS floppy image in
slot 6, drive 2. With MAME place fds6d2.po next to mame-run.sh and start with
`DISKII=1 ./mame-run.sh`. A standard image occupies 143360 bytes.

```sh
mkdir /prodos
mount -t prodos /dev/fds6d2 /prodos
ls -la /prodos
df -h
umount /prodos
```

Skip mkdir when the directory already exists. Unmount before replacing
the image. Keep the MAME boot disk separate from the floppy images.

### Native memory allocation

265BSD keeps the common heap routines in the Language Card\. On the base 128 KiB machine, ordinary allocations do not load an overlay or copy the scheduler\. Moving a block with `realloc` can still use the overlay\. With at least five auxiliary banks, RAMWorks caches both overlay images\.

Each live allocation uses eight bytes of metadata and guards\. Freeing a block marks only its first and last payload bytes\. Heap corruption triggers SIGABRT and a damaged stack guard triggers SIGSEGV\. Diagnostics appear on the console first, then in `/var/log/messages`\. Use `ps -m`, `systat -malloc -1` and `sysctl vm.heap` to inspect memory use and errors\.

PCC programs linked with the heap routines run as BRK processes\. The linker strips optional symbols and sets A\_PROC\. Ordinary pointers and allocation sizes are 16 bits\. The initial break follows the loaded image at $8000\. Arguments begin at $9D00\. This leaves 7,424 bytes **including the program**, alignment and eight bytes per live allocation\. A request for 8 KiB cannot fit\. Never pass 65,536 as a single word, since truncation can turn a large request into a small one\.

Include `<stdlib.h>` for malloc, calloc, realloc and free\. Zero sizes return NULL\. calloc checks the product before multiplication\. realloc&#40;NULL,n&#41; allocates, realloc&#40;p,0&#41; frees, and failed growth preserves the original block\. The allocator searches gaps in an ordered list\. Removing a block joins adjacent holes and can lower the break\. Heap state follows ordinary process saves and fork\.

Include `<unistd.h>` for brk and sbrk\. brk&#40;address&#41; returns 0 or \-1\. sbrk&#40;signed\_increment&#41; returns the previous break or &#40;char \*&#41;\-1\. sbrk&#40;0&#41; queries it\. Changes cannot cut into a live block\. Raw reservations establish a floor for future allocations\. Avoid mixing manual changes and libc allocation in the same arena\.

#### Extended storage

For larger objects, `xmalloc(0, 2)` reserves 128 KiB and returns a handle\. Use `xread` and `xwrite` to transfer data\. On a 128 KiB Apple, extended storage uses disk swap\. See `man xmalloc`\.

Include `<xmem.h>`\. Pass sizes and offsets as **two unsigned 16\-bit words, low first**\. The K&R ABI requires both words, even when the high word is zero\.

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

A positive handle identifies a reservation\. Zero means failure\. xread and xwrite take &#40;handle, buffer, count, offsetLow, offsetHigh&#41;\. They return bytes transferred, possibly short on I/O error, or \-1 on failure\. Buffers must fit inside the program window or the user stack\. Unwritten bytes read as zero\. xfree returns 0 or \-1\. xram reports how many 8 KiB extents reside in RAM\. Handles belong to the allocating process\. The child of fork has no access to the parent’s handles\. Exit and exec make reservations reclaimable on the next allocation\. Never reuse a released handle\.

The global directory holds 63 handles\. Two 512\-byte blocks in AUX0 at $8000 and $8200 hold the directory, extent owners and per\-sector validity bits\. The temporary file pool skips these blocks\. The allocator reserves available RAM first, then 2,048 dedicated 512\-byte swap blocks immediately after V7\. Physical pages are written on demand\. A read\-only disk cannot supply new swap extents\.

|Auxiliary banks|RAM for xmalloc|Maximum with empty swap|
|--------------:|--------------:|----------------------:|
|1              |0 KiB          |1,024 KiB              |
|4              |8 KiB          |1,032 KiB              |
|16             |16 KiB         |1,040 KiB              |
|64             |288 KiB        |1,312 KiB              |

Banks 3 and 4 contribute $2000\-$3FFF when present\. Upper windows at $A000\-$BFFF start at bank 16, or bank 30 when 64 banks are present to leave room for tmpfs\. Reservations round up to 8 KiB\. Transfers check the exact requested length\. No pointer spans a bank boundary\.

#### Memory checks without an MMU

The scheduler loads a 1 KiB guard module at $6B00\. Two sectors from the PROC area provide this code\. While the scheduler runs, AUX0 $8400\-$87FF holds the overlapping part of the shell variable table\. Saving and restoring those variables costs 2 KiB of copying per scheduler invocation\. There is no such copy per allocation\. This reservation reduces the shared temporary pool by two pages\.

A live block contains a 16\-bit next pointer, a 16\-bit length including both guards, two front bytes &#40;A5 5A&#41;, the exact payload and two trailing bytes &#40;5A A5&#41;\. The allocator checks the context, lengths, address order and guards of visited nodes before modifying them\. A moving realloc also validates the rest of the list\. An invalid free or realloc pointer, a damaged linked list or a guard mismatch terminates the task with SIGABRT &#40;6, status 134&#41;\. A repeat of the last freed address is classified as a double free until another allocation replaces it\. There is no periodic heap scan\. The allocator marks the first and last payload bytes DD on release, including a move\. A one\-byte block has a single endpoint\. No quarantine is retained\. The next allocation can immediately reuse the address\.

The stack has eight A5 bytes at $0100\. A broken guard at a return to the scheduler triggers SIGSEGV &#40;11, status 139&#41;\. An interrupt or a syscall must reach the scheduler for detection\. A sampled peak can miss deeper calls between samples\. Transfer buffers must fit in the application window or the live saved stack above the trap frame\. The syscall path window requires a NUL within 48 bytes\. Extended handles carry a process ownership check and a generation from 1 to 127\. Generations wrap\. A child must obtain its own handles\.

- `ps -m` reads the saved image of each eligible process\. HEAP\-B is the break minus the loaded image end, including holes and sbrk reservations\. STACK\-PEAK is the sampled depth in bytes\. A dash means unavailable\.
- `systat -malloc -1` displays one sample\. `sysctl vm.heap` shows calls, guard or list faults, invalid pointers, repeated releases, exits with live allocations, rejected buffers or paths and invalid handles\. A repeated address is a subset of invalid pointers\. Live exits count ordinary heaps remaining at normal trap exit, not leaked bytes\. Calls wrap at 65536, event counters at 256\.
- `sysctl vm.stack` shows faults and the sampled maximum\. Explicit `sysctl kern.textcheck` compares $1200\-$4DFF with 30 root disk blocks\. Results are 0 for equal, 1 for mismatch and 2 for a read failure\. This check is excluded from \-a\.

The fault reporter runs on the kernel stack at a scheduler boundary\. It bypasses shell redirections, flushes a timestamped diagnostic to the console and then appends that line to `/var/log/messages`\. The usual signal and status records follow at the next shell logging point\. The reporter lives in a separate disk overlay\. It loads only on faults or normal exits with a nonempty ordinary heap\. On such exits it checks the remaining list and counts live blocks and payload bytes\. A leak alone preserves the exit status\. Storage errors can prevent logging\. If the reporter cannot load, the kernel fails closed with SIGABRT\.

For native PCC programs, `<errno.h>` exposes a process\-local word for memory calls\. Unsatisfied allocations and size overflow set ENOMEM\. Invalid extended transfer buffers and stale or foreign handles set EFAULT\. These are recoverable errors\. Check the return value first\. Only inspect errno after a failure\. No console or journal traffic is generated for these routine errors\.

These are diagnostics\. Direct stores can still corrupt the kernel, overwrite both metadata and guards, or bypass a guard\. RAMWorks separates saved images and supplies storage for extended objects\. It cannot enforce access permissions\.

#### Resident heap and overlay cache

At boot, the kernel copies the 65C02 routines in `kernel-src/heap.inc` from the last two sectors of the clock image into the Language Card at $E100\-$E3D1\. These sectors already travel with the boot overlay\. A small routine in the resident I/O area updates block lengths\. Each process retains its own break and allocation list\. The fast path uses zero\-page scratch only during BRK 70\.

The allocator walks the ordered list, reuses gaps and adjusts the break when the last block changes\. The common path for malloc, free, calloc, brk, sbrk and in\-place realloc leaves the scheduler in place\. calloc still clears the allocated payload\. Growth that cannot fit in place enters the C allocator, which can find a different gap, move the payload and preserve the original allocation if growth fails\. The two implementations share the same 4\-byte block header\.

C4 borrows the same Language Card area for its symbol table\. Its frontend marks the resident code unavailable at $E0F2 before writing symbols\. The next ordinary heap request uses the C path and restores the two sectors from disk\. If either read fails, the flag stays set and subsequent requests retry\.

|BRK 70 operation    |Disk path, overlay blocks|Cached path, overlay bytes copied|
|--------------------|------------------------:|--------------------------------:|
|resident heap       |0                        |0                                |
|fallback for realloc|8                        |4,096                            |
|extended storage    |20                       |10,240                           |

The extended allocator’s scratch area ends at $B7FF\. Only 12 blocks of PROC need restoration after loading the eight\-block allocator\. xfree and xram also skip the validity bitmap read\. The figures exclude user data, clearing, metadata, process launches and C4 recovery\.

With at least five auxiliary banks, boot caches eight allocator blocks in bank 3 and twelve scheduler blocks in bank 4, starting at $A000\. The selector at $D000 enables both copies only after a complete preload\. On failure it keeps using disk\. The transfer loop masks interrupts for one 256\-byte page at a time\. No cached overlay operation requires disk reads for code\. Data stored in swap can still require disk I/O\.

### X80 extended window

Classic A\_CALL commands enter at $8000\. Extended A\_CALL images enter
at $7000 and share 20480 bytes through $BFFF between text, data, BSS
and arena\. Link with x80/x20\.cfg or use native ld \-X\. The latter
selects the smaller window when possible and includes a three\-byte
jump\. Use fully linked images without relocation or symbol trailers\.

The gate preserves the original 768\-byte shell buffers at
$0A00 and $0D00\. A stream longer than 768 bytes keeps its first
256 bytes in memory and uses 512\-byte spool blocks on disk\. The two
streams have separate extents\. Shell substitution uses its own capture
area\. The existing limit of 154 bytes after trimming trailing line
feeds still applies\. These foreground pipes run sequentially\.

While an extended command runs, the live gate fits in $6B00\-$6BFF\.
DMA reuses $6C00\-$6DFF after setup\. RTC and Disk II code temporarily
replace five pages of the inactive DIAG overlay at $FA00\-$FEFF\.
The Disk II scratch page is $0900\. The entry stub preserves nine
512\-byte frames in AUX0 at $3E00\-$4FFF\. It remaps only V7 slots
15 through 23 and invalidates their tags on return\. Other cache
slots, including RAMWorks slots, remain available\.

Before the executable read, a temporary unrolled loop clears each page
that will not be completely loaded from disk\. The software stack then
descends from $7000 with 496 bytes above a 16\-byte guard\. A mismatch
returns failure\. This detects damage on return only\. Avoid legacy
absolute scratch addresses in the new window\. IRQs remain active
during command execution\. Cooperative background dispatch is suspended\.
PCC, as, ld and ld32 retain their classic entry and scratch areas\.

### R65B execution and memory requirements

An 0407 image with flags 2049 or 2053 contains a one\-byte placeholder
or an X80 foreground prefix\. The 18\-byte R65B descriptor follows the
prefix\. Its seven little\-endian words specify application text, DATA,
BSS, zero page, minimum heap, minimum stack and relocation count\. The
scheduled image and five\-byte fixups follow\. A record gives the offset,
kind &#40;32 low, 64 high, 128 word&#41; and full addend\. Optional BRK32 images
append a 4096\-byte supervisor and aligned MP1 pages\. The outer syms word
covers the descriptor through the supervisor\. The outer reloc word is
the MP1 payload length in bytes\.

execve validates argv and envp, then checks and applies fixups in order
in batches of 16\. Images up to 768 bytes use temporary MAIN storage\.
Larger replacements save the original pages in a dedicated 14\-block
extent before writing MAIN\. A failed restore terminates the caller\.
BRK accepts 6912 bytes including BSS, heap and stack\. Larger images
require an explicit BRK32 variant\. X80 uses the foreground call ABI and
cannot replace a scheduled job\. The linker cannot infer minimum dynamic
memory from file length\. Use tools/reloc0407\.py with –heap and –stack\.
Treat variants as separate implementations requiring behavioral tests\.
See the process services section for the process interface\.

### BRK32 and BRK32 overlays

BRK32 runs host\-built 65C02 code in AUX\. The disk container is a scheduled
0407 MP1 executable with BR32 at file offset 24\. A 4 KiB supervisor lives
in MAIN at $8000\-$8FFF\. Scheduling saves nine MAIN blocks &#40;4\.5 KiB&#41;
including the hardware stack and mailbox, or thirteen when the MP1
staging buffer holds the result of a page load\. The normal BRK loader,
PCC output, MP1, MB1 and foreground ABI remain available\.

AUX layout for a BRK32 process:

- $0800\-$87FF: 32 KiB total for startup, code, constants, data, BSS
  and heap\. No individual malloc can consume all 32 KiB\.
- $8800\-$8FFF: identical interrupt bridge on both sides of RAMRD\.
- $9000\-$97FF: 2 KiB cc65 software stack, growing down from $9800\.
- $9B00\-$9CFF: environment\. $9D00 contains command arguments\.
- $9F00\-$9FFF: syscall mailbox\. The bridge copies arguments and data\.
- $A000\-$BFFF: optional 8 KiB overlay window, outside the 32 KiB arena\.

The hardware stack and cc65 zero page stay in MAIN\. The normal scheduler
saves and restores them\. The mirrored bridge masks interrupts, restores
MAIN reads and writes, and forwards a real IRQ through the kernel vector\.
A synthetic return frame restores the guest mapping after scheduling\.
No IRQ source means no forced preemption of a CPU loop\. An explicit
mpyield still enters the scheduler\. No MMU protects either address space\.

Service 91 request 10 takes COUNT 34 at entry and 35 before fork\.
A failed launch returns 126\. With at least three selectable AUX banks
&#40;256 KiB including MAIN&#41;, each process gets one bank\. Fork copies up
to the rounded heap break, then copies the bridge, live stack pages,
environment, arguments, mailbox and any overlay window\. The fork wrapper
passes the current break\. Without a known break the whole arena is copied\.
No copy\-on\-write\. Exit and successful exec drop the lease\. A failed
lookup keeps the original image\.

On a base 128 KiB IIe, a writable boot volume is required\. AUX0 is
time\-shared\. Three reserved extents of 92 blocks hold the system and
two process snapshots &#40;$0800\-$BFFF&#41;\. The supervisor stages all but the
last input chunk before borrowing AUX0\. A dense snapshot transfers
76 blocks without overlays or 92 with the optional 8 KiB window\.
The system image stays dense\. For each guest, the supervisor records
which 512\-byte blocks in $0800\-$87FF are entirely zero\. It checks every
byte before marking a hole\. Offsets stay fixed\. A restore clears each
hole unless the outgoing image already left that block zero\. The bridge,
stack, mailbox and overlay never use holes\.

MAIN $8500 and $8503 park and restore a guest\. On a yield or IRQ the
scheduler can hand AUX0 directly to a second ready BRK32 process in
the same foreground pair\. Both supervisors must have yielded with
matching window sizes and no intervening service\. The kernel checks
alarms, sleep, signals, stopped jobs, console interrupt keys and the
AUX0 loan\. Ineligible pairs go through the ordinary scheduler\. With
overlays, only the nine slot\-1 context blocks in the shared top 8 KiB
need to pass through the system snapshot on a direct switch\.

A sole foreground parent can save one private snapshot and let its
child inherit live AUX0\. The regular kernel fork still allocates the
PID and updates file references\. Where immediate inheritance cannot
be guaranteed, both images are saved\. The default disk\-backed slice
is 240 timer units\. A firmware error while exchanging live guests
forces a ROM reset\. Use a reliable writable volume\. A controller
that silently drops writes cannot be detected by the swap path\.
Two AUX banks are unsupported\.

RAMWorks fork scans the copied pages\. Zero pages are cleared directly
in the child, while populated pages use a MAIN buffer between bank
selections\. Parent and child retain separate writable images\.
The 65C02 context loop in kernel\-src/swap65\.inc chooses AUX or disk
once per transfer and counts the blocks actually processed\.
The BRK32 supervisor provides the extended entries at $8506\-$850F\.
Older supervisors advertising the original flag use the regular hooks\.
See docs/SWAP\.md for the CPU profiles and the measurement protocol\.

With 3 through 12 AUX banks, logical banks 1 and 2 are candidates\.
Larger machines use the last four logical banks\. The kernel checks the
tmpfs and extended allocation maps before lending high banks\. GNU AUX
and BRK32 sessions are mutually exclusive\. Process slot limits do not
change for BRK32\. A live conflicting scheduler context blocks admission\.
The first loan restricts scheduler backing for the group to avoid moving
suspended images\. Small systems then use AUX0 and disk swap\. The next
independent group starts with the normal RAM backing\. A child reservation
uses a nonzero index, so a free first slot alone cannot satisfy fork\.
Rebuild BRK32 programs with the matching supervisor for the fork protocol\.

Build from the project root using cc65 on the host:

```
python3 bin-src/brk32/build.py -o example example.c
python3 bin-src/brk32/build.py --overlays 2 -o example example.c
```

Define int entry&#40;void&#41;\. Include io\.h for BRK I/O, brk32\.h for fork,
execve, brk, sbrk and overlay, and stdlib\.h for the private heap\.
BRK32 provides a cc65 runtime subset, not the complete native PCC libc\.
Use mpwait&#40;&#41; and FD for child status\. execve marshals path, argv and
envp through MAIN\. Do not pass AUX addresses directly to arbitrary
kernel services\. Custom signal handlers and xmalloc are not bridged\.

Overlay IDs are zero based\. Use \#pragma code\-name &#40;“OV0”&#41; and restore
“CODE” for resident functions\. Call overlay&#40;id&#41; from resident code and
check for zero before calling the newly mapped functions\. Up to 60
overlays are packed in four 2 KiB chunks each\. A missing ID leaves the
current window intact\. A disk error partway through a load can leave a
partial window\. Reload before use\. Keep mutable state in the resident
arena and do not call stale function pointers\. No automatic nesting,
prefetch or overlay cache is provided\. Keep the executable on disk\.

The guest heap uses 16\-bit pointers, eight bytes of overhead per block,
an ordered live list, boundary checks and first/last\-byte poisoning\.
Detected damage exits with status 134\. The private allocator does not
publish kernel heap statistics or a kernel corruption log\. Raw break
changes are refused while allocations are live\. sbrk&#40;0&#41; remains valid\.

Run br32 or br32ov from the shell\. The latter also tests replacing a
BRK32 child with a fresh BRK32 image\. See bin\-src/brk32/probe\.c\.
For the cycle comparison, use the Apple2js dependencies from EMULATORS\.md:

```
python3 tests/brk32-current.py "$deps" 1
python3 tests/brk32-current.py "$deps" 64
```

The harness adds a classic reference to a temporary disk\. BIT $9F07
marks phase boundaries without changing memory\. Launch includes shell
dispatch\. forkFirst ends at the first return in either process\. The
full fork phase includes two CPU loops, failed and successful exec,
and wait\. The overlay build executes a different child target\.
CPU cycles exclude real hardware disk latency\.

### Multi\-bank programs

#### Hack and RAMWorks

On a 4 MiB RAMWorks card, banks 41 through 63 hold the 2,148 sectors
of /tmp. The other 41 banks remain available after boot. The free command
reports 2,688 KiB including main memory.

Hack requests banks 13 through 40 when it starts. The kernel checks live
processes, extended allocations and the /ram page directory before granting
exclusive use. If a bank is occupied, the request fails without evicting
data. Close conflicting programs or move files out of /ram and retry.
During play the scheduler admits at most 12 processes. The last guest
exit restores the normal limit and releases the banks. The capacity and
contents of /tmp are independent of this allocation.

The Hack table reader keeps its bank selector and saved address in the
guest mirror at $9CFA and $9CFD through $9CFE. During a table lookup,
ALTZP is off and the language card belongs to the kernel.

#### Scheduled banked programs &#40;MP1&#41;

The scheduler and execve accept 0407 images with A\_MULTI \| A\_PROC
&#40;1025&#41;\. Each has 4096 resident bytes at $8000\-$8FFF and one replaceable
2048\-byte instruction window at $9000\-$97FF\. The cc65 software stack
starts below $9B00\. The next 512 bytes hold the private environment\.
The header stores 4096 in codeSize, 512 in bss and zero in data\.
The combined syms:reloc length allows 1 to 4095 complete banks\. Launch supplies the inode at $8006\.
Keep the backing executable installed and unchanged while it is running\.

BRK 81 takes a zero\-based bank in $9F04 and returns 0 or 255\. The kernel
checks the executable header, permissions and bank range, then reads into
overlay scratch\. It replaces the active window only after a complete read\.
A bank call must pass through resident code\. bin\-src/mp/call\.h restores
the previous bank before returning, including for nested callbacks\.
Mutable globals belong in the resident part\. Replacing a bank discards
writes to the window\. A bare function pointer cannot identify a bank\.

The existing 8 KiB snapshot includes the active window, registers, stack
and globals\. fork copies this state\. Process switches use the scheduler’s
usual AUX slots or swap\. Code comes through the V7 cache, with no fixed
RAMWorks minimum\. The foreground MB1 ABI retains its 16 KiB Xapi layout\.
It cannot run as an MP1 process because its upper half overlaps PROC\.
The C packer emits resident entry stubs and ZP gates for MP sections\.
The kernel advertises a private process bank at $9F0E\. The loader
installs the validated window there once per mpmap\. The active code
runs at $9000 in AUX, while globals and stacks stay in main memory\.
A forked child reinstalls the inherited window in its own frame\.
Without a private bank the gates execute from main memory\. Legacy
assembly and prebuilt objects keep their original mapping contract\.

Cross\-build the supplied test from the project root\.

```
python3 bin-src/mp/build.py --banks 3 -o mpcheck bin-src/mp/probe.c
```

Run the following checks on the host with the Apple2js dependencies\.

```
python3 tests/mp-current.py DEPS 1
python3 tests/mp-current.py DEPS 64
```

The private test disk includes a truncated bank\. A rejected execve must
preserve the caller\. A separate child replaces itself with mpcheck,
receives an explicit environment and exits with status 17\.

#### Foreground banked programs &#40;MB1&#41;

Cross\-compile on the host\. Both code and data run on the 65C02 without a
host service\. The 0407 flag A\_MULTI &#40;1024&#41; combines with A\_CALL &#40;4&#41;\.
The loader checks the available AUX bank count before calling the
bootstrap\. The 12 KiB resident region at $8000\-$AFFF holds the runtime,
shared globals, ordinary functions and buffers\. A 4 KiB staging
window occupies $B000\-$BFFF\. The first ten bytes hold a JMP, MB1, the
minimum AUX count, the code cache frame count and the executable inode
supplied at launch\. A module count and optional pack stem follow\.

Use x80/multi/mbtest\.c as a complete example\. Set REFERENCE\_IMAGE to the path of the reference disk\. From the project root run

```
python3 x80/multi/mbuild.py --modules 2 --data-kib 16 -o example x80/multi/mbtest.c
python3 x80/multi/install.py "$REFERENCE_IMAGE" example example.po
python3 tools/fsck.py example.po
```

Boot example\.po and run example\. The installer creates a new disk file\.
The build accepts multiple C and ca65 files\. Split large builds into
translation units to stay below ca65’s per\-object segment limit\.

Declare mbmain&#40;int argc, char \*\*argv&#41; as the resident entry\. Put banked
functions in MB0, MB1 and so on with cc65 code\-name pragmas\. Each has
the signature unsigned function&#40;unsigned argument&#41;\. Call across modules
through mbcall&#40;module, function, argument&#41;\. Pair each callback address
with its module ID\. A bare address cannot identify the active window\.
Keep interrupt handlers, shared state and long\-lived pointer targets
resident\. Do not retain near pointers into a replaceable window or jump
across a gate with longjmp\. Each successful nested call restores its
parent by ID\. The runtime rejects calls beyond depth 12 and sets a sticky
mberror flag\. The hardware stack and C stack can impose tighter limits\.

Each cache or data frame uses $1000\-$1FFF of a detected AUX bank\.
Logical banks 0, 1 and 8 are excluded\. This leaves 61 frames with 64 AUX
banks\. Only this slice is available to MB1\. Other regions hold task images,
filesystems, caches and kernel scratch\. There is one foreground owner\.
The C packer links module bodies at $1000\. A cache hit selects the
existing AUX frame\. The processor fetches code there, with main ZP,
stack and writes\. The shared ZP gate at $40\-$5F handles reads and
resident calls\. IRQs are masked during direct execution\. Handwritten
assembly must observe this ABI\. Long loops should return to resident
code periodically\.

By default the loader reserves the minimum data budget and uses spare
frames for code, up to the number of modules\. One code frame suffices
for nested calls\. Use –cache N to request a fixed cache size\. Cache
misses load 4096 bytes from V7\. Replacement is round\-robin\. The runtime
can address up to 1024 modules\. Up to 12 are appended to the executable\.
Larger builds place eight modules per file under /lib\. Preflight checks
all pack sizes\. A read failure unwinds to the bootstrap\. The test with 257
modules uses two live functions and padding to exercise wide IDs and
return across packs\. It is not a 1 MiB application benchmark\.

The –data\-kib argument sets the minimum data capacity\. All remaining
frames are available to mballoc\. mbfreebytes reports unassigned bytes\.
mbptr is a 32\-bit reference with an 8\-bit object tag and a 24\-bit offset\.
Add byte offsets and use mbread or mbwrite\. They return 1 on success,
0 on a bounds or tag error\. mbfree accepts only a base reference\.
mbcalloc validates the product before allocating\. mbrealloc links or
releases frames in place and preserves the old object on failure\.
mbsize returns the logical byte count\. mbmove checks both ranges before
copying in 128\-byte chunks, backwards when needed for overlap\.
There are 16 live objects\. Allocation rounds up to 4096 bytes and reads
of unwritten pages return zero\. Generation tags wrap after repeated reuse\.
This API cannot protect unchecked near pointers on a machine without an MMU\.

Scheduled PCC programs use xmallocram&#40;low,high&#41; from xmem\.h through
BRK 70 operation 11\. It uses the process\-private xmalloc pool in 8 KiB
extents and fails atomically if there is insufficient RAM\. Use xread,
xwrite, xram and xfree\. Ordinary xmalloc retains its swap fallback\.
The MB1 code loader is for foreground commands\. It does not convert an
existing A\_PROC binary or automatically widen C pointers\.

## Utilities and interactive programs

### Shell and console

Interactive shells refresh three shell variables at line entry and submission\. The default environment exports COLUMNS, LINES and TERM\. BRK 54 with argument 0 returns columns and rows at $9F80 and $9F81\. Argument 1 takes a zero\-based row and column in the same bytes and rejects off\-screen coordinates\. The libc wrapper accepts descriptors 0 through 2 for the shared console and reports zero pixel dimensions\. There is no SIGWINCH\.

The interactive shells share line editing and history\. Typing over existing text replaces one character at a time and typing at the end appends characters\. Ctrl\-P and Ctrl\-N recall commands, Ctrl\-A and Ctrl\-E move to the ends of the line, and Tab completes names\. Within a name, a unique match replaces the remaining component and keeps the following path and arguments\. The native cursor highlights the character under it\. Ctrl\-K and Ctrl\-O delete to the end of the line\. At the end of a line, Ctrl\-K retains the Apple keyboard’s up\-arrow function\.

Ctrl\-D on an empty line leaves the current shell\. A nested shell returns to its caller\. Leaving the main shell ends the console session and triggers a restart by `init`\.

#### Native curses

The library provides immediate\-mode output on one screen\. There is no window tree, terminfo database, color API or deferred refresh\. `getch` reads the console\. `refresh` and `endwin` require no screen\-buffer copy\. Link with `cc -c demo.c` followed by `cc -o demo demo.o -lcurses`\. The same routines are available through libc for single\-source builds\.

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

The tests in `tests/console-current.py` compile and execute a native program\. `tests/devices-current.py` drives simulated slot ROMs, registers and socket rings\. These tests do not verify electrical timing, analog video output, firmware variants or a physical network connection\.

### Command search and games

Both shells start with PATH=/bin:/usr/bin:/usr/local/bin\. Use Tab to
complete a command\. Optional programs live in /usr/local/bin\. Data files
for the games are under /usr/games\. Press Escape to leave a game\.

```
echo $PATH
ls /usr/local/bin
arithmetic + 12
quiz state capital
man backgammon
```

The process loader, the foreground loader and the pipe classifier
share findCommand in kernel\-src/hw\.s\. A slash bypasses PATH\. The final
variable slot holds PATH outside the scheduler scratch area\. The value
can contain up to 42 characters\. After the listed directories, a bare
name still falls back to the current directory for native build scripts\.
Use explicit paths in untrusted working directories\. A new console
shell gets the default PATH on respawn\.

Games are cross\-built as individual 65C02 a\.out commands\. They need no
host process at run time\. The V7 reference files are in contrib/v7/games\.
The active ports and console adapter are in x80/games\.

- fish retains the V7 card logic and corrects the order of the mark arguments\.
- backgammon uses compact move records and examines up to 128 candidates\.
  It retains the V7 human move interface including voluntary passes\.
- arithmetic retains operand weighting\. Enter q for counts\. Timed scores
  and floating point averages are omitted\.
- fortune uses integer reservoir sampling\. hangman uses a 3866\-word
  subset of the V7 dictionary and accepts a custom word list\.
- quiz keeps the V7 answer grammar, including optional text and alternatives\.
  The supplied tables reflect 1979\. The original index entry pointing
  outside the distribution to a private German file has been removed\.
- chess uses V7 center weights with a new one\-ply 65C02 engine\. The
  PDP\-11 search routines, book, saved games and draw rules are absent\.
- lantern is an original exploration game\. V7 wump is not included\.

### V7 regular expressions

Use grep for basic regular expressions, egrep for extended expressions
and fgrep for literal text\. Quote patterns so the shell leaves ^ and \|
intact\. The same basic syntax works in sed, ed and vi0\. The extended
syntax also works in awk\.

```
grep -n '^root:' /etc/passwd
ls /bin | egrep '^(grep|egrep|fgrep)$'
```

The original grep\.c and egrep\.y are in contrib/v7\. The driver in
x80/re adapts V7 selection, counters and output to the foreground ABI\.
It reads 512\-byte blocks, accepts lines of up to 1024 bytes and stores
up to 510 bytes of patterns\. The command returns 0, 1 or 2 internally\.
The foreground loader reports both failure cases as shell failure\.

The basic engine shares sed bytecode, bracket sets, nine captures and
backreferences\. It bounds recursive matching at 12 levels\. grep limits
each pattern to 255 bytes and compiled code to 256 bytes\. The extended
engine uses the V7 egrep grammar with a precedence parser and computes
follow sets on demand\. It allows 95 tree nodes including the end marker,
eight character classes and six nested groups\. Both target ASCII text\.
Modern POSIX intervals and named classes are outside this V7 subset\.

grep and egrep link their engines directly\. sed separates compilation
and execution once per invocation\. ed, vi0 and awk share a resident
bridge at $8000\-$81FF\. On the first regex request the bridge saves
the caller bytes, loads /lib/bre or /lib/ere at $8200, and saves the
pristine engine before its first instruction\. Subsequent requests copy
code in both directions via Xapi\.aux, using 512\-byte chunks\. No edited
text, open file or match pointer lives in a cached code frame\.

The bridge uses the exclusive foreground MB1 windows $1000\-$1FFF\.
awk needs 14 chunks across logical banks 2 and 3 &#40;four AUX banks total&#41;\.
ed and vi0 need 22 across banks 2 through 4 &#40;five AUX banks total&#41;\.
Logical indices go through bankmap\. The cache lasts for one command\.
Another command may reuse those frames\. No allocation persists across
exec\. The engine is reinitialized for each call\. This is a code cache,
not a cache of compiled patterns\.

With insufficient banks, the bridge reloads the engine and restores the
caller via VFS for each attempt\. Keep the binaries at their installed
paths\. vi0 has four 512\-byte text pages, a literal fast path and a
511\-byte line limit for regex searches\. Editor replacement text remains
literal\. Use sed for capture expansion or longer lines\.

### V7 stream editor

The V7 stream editor `sed` reads files in 512\-byte blocks\. Pattern and hold spaces each accept up to 1024 bytes\. Use man sed for commands and limits\.

The original files are in contrib/v7/sed\. The port in x80/sed uses two overlays\. The foreground loader starts /bin/sed at $8000\. sed0 compiles addresses, regular expressions, labels and commands\. The resident page calls the VFS to load /lib/sedrun at $8100\-$B3FF\. The interpreter reuses compiled pointers at $B400\-$BFFF\. The linker bounds the two images and the build compares their shared layouts\. The substitution buffer uses foreground scratch at $7100\. No temporary file or extra RAMWorks bank is required for this handoff\.

The script compiler accepts up to 47 commands and 1800 bytes of compiled expressions and text\. Lines exceeding the buffer limit produce an error\. Pattern matching uses the V7 bytecode and a bounded recursive matcher\. The shell preserves quoted spaces in sed arguments\. As with other foreground overlays, pipelines use the shell’s staging area\. For large inputs, supply the filename directly\. The w command opens and truncates its output during script compilation\.

```
sed -n '1,5p' /etc/motd
```

### Lex, yacc and awk

Both lex and yacc accept piped input without a filename or with \-\. The host builds the three binaries for the 65C02\. Native PCC can compile small generated C programs\. The examples below use a fresh working directory with no previous generator output\.

Definitions, literal strings, character classes, dot and greedy \*, \+ and ? are available\. The longest candidate wins, with ties in source order\. No backtracking within a rule, groups, alternation or start conditions\. Input is split at LF or 128 bytes\. Up to 16 definitions, 24 rules and 6144 source bytes\.

Limits: 6144 source bytes, 15 terminals, 30 user symbols, 23 productions, 94 item positions, 39 states and 46 parser stack entries\. Symbols must be at most 13 bytes\. No error recovery, typed values or mid\-rule actions\.

BEGIN, END, NR, NF, $0, $1 to $32, $NF, FS, OFS, length&#40;&#41;, print, printf &#40;%s and %d&#41;, next, exit, assignments, \+=, \-=, \+\+, integer arithmetic and comparisons\. Patterns support /text/, ~, \!~, dot, anchors and star\. Use for &#40;k in a&#41; print k,a&#91;k&#93; to iterate keys\.

The original Research Unix sources are preserved in contrib/v7\. The implementations in x80 use the foreground ABI\. The SLR generator computes nullable, FIRST and FOLLOW sets, then builds LR&#40;0&#41; item sets\. Shift wins an unresolved shift/reduce conflict and the earlier production wins a reduce/reduce conflict\. Generated programs still have to fit the 7424\-byte BRK link limit\. Use a pipe because shell input redirection appends a file argument\.

```sh
cd /usr/src/lang
awk -f bykey.awk rows
lex math.l
yacc -d math.y
cc -o math y.tab.c
cat formula | math
```

The calculator prints  `answer 14`\.

### V7 utilities and libc

The system provides cal, checkeq, comm, factor, false, fgrep, join, look, primes, random, split, true, tsort, tty and yes\. Use man followed by a command name for options\. The external true and false binaries coexist with shell builtins\.

The PCC library adds time, alarm, sleep, index, rindex, swab, ltol3, l3tol, atol, srand, rand, dup, pipe, kill, isatty, mkdir and rmdir\. See man v7lib\. PCC handles the 32\-bit return from atol\. The routines use the 65C02 calling convention and the local BRK interface\.

Each reader in a two\-input filter copies a block from the shared BRK window into a private 128\-byte buffer before writing output\. For repeated keys, join rewinds the second input using its logical byte offset\. Use sorted LF\-delimited text and a seekable second file\. Field lists are limited to 20 fields per input line and 383 bytes per line\.

Use fgrep for literal patterns\. The combined pattern limit is 1024 bytes including terminators\. Input lines may contain 511 bytes\. Use look with an explicit file when the dictionary is absent\. Use shell redirection for uniq output\. Numeric factorization uses unsigned 32\-bit values\.

### Network commands

On any supported card, run `dhcp` to request a lease or `dhcp -r` to use the startup settings.
Use `ftp` for interactive transfers. For a single download to a new V7
file, `smb get` and `nfs get` bypass the mount index and disk window.

```sh
smbprobe 192.0.2.10 public
smb ls 192.0.2.10 public
smb get 192.0.2.10 public note /copy1
nfs 192.0.2.11 892 /export
ls /net
nfs get /net/note /copy2
nfs umount
```

The legacy `/net` route serves `ls`, `cat` and `nfs get` only. Use
`mount -t nfs` with a local directory for normal program access.
The NFS reader requests up to 1,024 bytes at a time. It reuses the XDR
request template, updates the offset and count, and passes the validated
payload to the consumer directly from the receive buffer.

#### Pulling a directory with rsync

The cc65 X80 client uses protocol 29 and an anonymous rsync module on
plain TCP. Use an IPv4 address and a trusted network. The double colon
selects port 873. For a different port, use `192.0.2.1:8873:pub/`.

```sh
rsync --list-only 192.0.2.1::pub/
rsync -vv --whole-file 192.0.2.1::pub/file /file
rsync -v --verify-disk -rtp 192.0.2.1::pub/ /mirror
```

Recursive mode needs write access to `/.rs65-list`. Use a dedicated V7
directory and names of up to 14 bytes. The client skips files whose
size and mtime match, so a change that preserves both can be missed.
It transfers changed files in full, preserves rwx bits and mtime, and
leaves extra local files in place. The receiver checks the MD4 digest.
`--verify-disk` also rereads the staged file on V7 before installation.
`-vv` or `--progress` reports progress every 16 KiB.

### Applesoft and local video

A text callback can park its host frame until the next request\.
The gate holds the original stack pointer and uses the suspended
pointer as the IRQ stack base\. Resume copies only mutable gate pages\.
A different command re\-enters the resident parser after unwinding\.
The prompt editor occupies MAIN $B900, separate from the AUX
writer descriptor at the same address\. Synthetic inode byte 50
marks eligible native text files\. This is a selection hint only\.
See APPLESOFT\.TXT for the PC profiler and cold/warm RUN procedure\.

The separate apltext overlay stores record widths in the four channels\.
The shared sector holds 432 bytes of state and an 80\-byte payload\.
The native writers patch existing byte ranges without reallocating the
file\. ProDOS index entries already point to physical blocks\. 16\-sector Apple DOS
also updates normalized V7 mirror pages using direct or indirect pointers\.
Growth retains the full replacement path\. Text and native writer code
occupy separate RAMWorks cache slots during repeated overwrites\.
See APPLESOFT\.TXT for POSITION and record addressing\.

The Applesoft text overlay passes one buffered request to the ProDOS
or 16\-sector Apple DOS writer\. After a catalog update, channels resolve their paths
again because the mounted index may have changed\. RENAME edits the
native directory entry without moving the data\. DELETE updates the
catalog before releasing blocks\. These operations are specific to the
Applesoft interface\. See APPLESOFT\.TXT for examples and restrictions\.

```
mkdir /dos
mount -t dos33 /dev/fds6d2 /dos
ls -la /dos
file /dos/HELLO
applesoft /dos/HELLO
umount /dos
```

Substitute /dev/hd2 for a 140 KiB image presented as a block device\.
For ProDOS, use mount \-t prodos /dev/hd2 /pro and run applesoft /pro/HELLO\.
The device and mount point must be free\. 16\-sector Apple DOS defaults to ro\.
For writable images use mount \-t dos33 \-o rw /dev/hd2 /dos or an fstab
entry with type dos33 and mode rw\. Unmount before changing media\.

The catalog, track/sector chains and extents are checked while mounting\.
35 tracks, 16 sectors per track, 256 bytes per sector and the standard
VTOC are required\. ProDOS block order is the default\. Standard descending
catalog links allow detection of flat DOS sector order\. A nonstandard
catalog may require conversion to ProDOS order\. No 13\-sector or
custom protection schemes\. Reused sectors, loops and oversized indexes
fail the mount\. Each of the 16 slots has 336 private blocks on the system
disk\. This snapshot requires a writable root
disk and does not track external changes\. df reports space in 512\-byte
units\. Sparse files may exceed the index capacity\.

The writer checks the VTOC and all live chains before allocating new
sectors\. It reserves tracks 0 through 2 and 17\. New data and T/S lists
are verified before updating the VTOC and catalog\. Old sectors are freed
last\. A power loss can leak sectors\. Use a standard writable image with
a descending catalog and the BSD6 block bridge\. Physical Disk II writes
are unsupported\. Use write and append for DOS text, cp from a primary V7
file for a new B file &#40;load address zero&#41;, and SAVE for Applesoft A files\.
Names must start with a letter and contain up to 14 letters, digits,
underscores or periods\. Locked files and changes of type are refused\.
Direct vi writes, redirection, rm and mv are unsupported on DOS volumes\.

The flat directory exports uppercase names with spaces and slashes
mapped to underscores\. A tilde and a two\-digit index distinguish long
or conflicting names within the 14\-byte V7 limit\. DOS text is converted
to seven\-bit text with LF endings\. A/I and B lose their two\- and four\-byte
headers, respectively\. file uses the source type stored in the mounted
inode\. Copying to V7 does not preserve that metadata\.

Run applesoft without arguments for the 40\-column prompt\. For example,
enter 10 PRINT “HELLO”, then RUN\. EXIT at the prompt returns normally
to the shell\. Ctrl\-C interrupts the session\. A file argument
expects a tokenized Applesoft program linked at $0801\. The loader checks
line links and ordering\. The last two bytes are zero\. END returns to the
shell in file mode\. The prompt adds the following commands\.

```
PR#3
IN#3
PREFIX /pro
PREFIX
CAT
CATALOG /dos
LOAD HELLO
SAVE /home/COPY
LIST
RUN
RUN /dos/HELLO
IN#0
PR#0
EXIT
```

The direct prompt starts in 40 columns and prints a command summary\.
PR\#3 clears the local text window and selects 80 columns with a block cursor\. PR\#0
clears it and selects 40 columns\. IN\#3 selects the local keyboard
handler with a block cursor in 80 columns\. IN\#0 restores the plain
keyboard handler without changing display width\. Both paths retain
Ctrl\-C and scheduler polling\. The four selectors also work in numbered
programs\. Other slots remain restricted\. These are local handlers,
not arbitrary slot firmware calls\. EXIT is a direct command only\.

PREFIX without an argument prints the session directory\. The initial
value is the program directory or, interactively, the shell directory\. Paths are VFS paths, including
mounted 16\-sector Apple DOS and ProDOS directories\. An exact match takes precedence
over a unique case\-insensitive match\. Ambiguous names fail\. The shell’s own directory is unchanged\. CAT and
CATALOG list a directory\. BAS marks an Applesoft file and DIR marks a
directory\. LOAD validates a tokenized file before replacing the program\.
RUN with a path loads and starts it\. Quote a filename starting with
a digit to distinguish it from a line number\. Plain RUN and numbered
lines continue through Applesoft\. These are direct\-mode commands\.
CAT, CATALOG, PREFIX, LOAD, SAVE, RUN, BLOAD and BSAVE also work
through the CSW output vector\. OPEN, CLOSE, READ, WRITE, APPEND,
DELETE and RENAME are available through CSW for sequential text\.
The KSW and CSW hooks use $AC00\-$ADFF\. Four channel records in
$AE00\-$AFA7 and one buffer at $AFB0 travel with the guest snapshot\.
CHR$&#40;4&#41; starts a command and carriage
return executes it\. LOAD abandons the current program and RUN starts
the replacement\. See [APPLESOFT\.md](APPLESOFT.md)\. End PRINT without a trailing
semicolon\. The command buffer holds 127 characters\.

```
BSAVE /tmp/picture,A$2000,L$2000
BLOAD /tmp/picture,A$4000
1000 REM DISPLAY ROOM
1010 D$ = CHR$(4)
1020 PRINT D$;"BLOAD IMG/ROOM";R;",A$2000"
1030 RETURN
```

Set R before GOSUB 1000 and select the display mode before loading\.
A specifies an address\. L specifies the byte count, required on BSAVE
and defaulting to the entire file on BLOAD\. Decimal and $hex work\.
B0 selects MAIN &#40;default&#41;\. B1 selects the AUX half of text page 1\.
For 80 columns, save two 1024\-byte files at $400, one with B0 &#40;odd
columns&#41;, one with B1 &#40;even columns&#41;\. Raw pages include screen holes\.
This is a memory copy, not a cursor or display mode restore\.

- $0400\-$07FF: text and low resolution, MAIN or AUX\.
- $0800\-$0BFF: second text/lores page, MAIN\. The BASIC program usually
  starts at $0801\. BLOAD refuses overlaps with active program text\.
- $2000\-$5FFF: HGR and HGR2, MAIN\. Each page is 8192 bytes\.
  AUX graphics would overwrite the kernel and are rejected\.

Invalid ranges, unsupported banks and file errors produce
?SCREEN I/O ERROR\. A media error after the transfer starts may leave a
partial screen\. V7 files contain raw bytes\. On ProDOS the type is BIN
with the start address in the auxiliary type\. 16\-sector Apple DOS uses the binary
address and length header\. Supply A explicitly on all filesystems\.
ASCII import, Integer BASIC and ampersand extensions are unsupported\.

SAVE follows line links from TXTTAB to the zero link below VARTAB\.
The program starts at $0801\. Variable values are not stored\. Use NEW
to clear the current program\. Names are limited to 14 characters\.
V7 stages a sibling, verifies the data and publishes the new inode
in a single directory block write\. Space for both copies is required\.
A failed staging write preserves the original\. This assumes atomic
512\-byte device writes\. An interruption can leave a temporary file
or an orphan\. Run fsck after a crash\. Hard links retain the old inode\.
16\-sector Apple DOS stores the two\-byte length before the program\. ProDOS requires a writable mount and a free
directory entry for a new file\. Replacement needs space for a second
copy\. SAVE writes BAS &#40;$FC&#41;, auxiliary type $0801, then refreshes the
mount index before returning\. 16\-sector Apple DOS also refreshes its index\.

SAVE overlays temporarily replace $8000\.\.$ACBF\.
Session BSS starts at $AEC0, the gate at $B000 and the return bridge
at $BC00\. The gate reads guest pages directly during file callbacks\.

Use PREFIX /usr/local/applesoft then CAT\. RUN RANDOM\.BAS loops until Ctrl\-C\.
RUN CURVE\.BAS draws a parametric curve\. COLORS\.BAS and HGR2\.BAS each wait for a
key twice\. LIST displays the program after LOAD\.

The patched CALL handler accepts only these monitor entry points\.

```
CALL -936    $FC58  HOME    Clear the active text window and home
CALL -868    $FC9C  CLREOL  Clear through the end of the line
CALL -626    $FD8E  CROUT   Carriage return
CALL -198    $FF3A  BELL    Ring the bell
CALL -1223   $FB39  SETTXT  Text mode
CALL -1216   $FB40  SETGR   Mixed low-resolution graphics
```

Other CALL targets end the session\. Use trusted programs\. The PEEK, POKE and WAIT hooks restrict
hardware access but the IIe has no hardware memory protection\. HGR and
HGR2 still overwrite program or variable storage in their own pages\. Use
a small program with suitable memory placement\. Double hi\-res and remote
or redirected sessions are unsupported\.

The foreground supervisor reserves the console PID and a page mask at
$68FC through $68FF\. x80/video\.h defines the lease and restores 80STORE,
40/80 columns, graphics, mixed mode, page and resolution\. A caller must
save any video memory it borrows\. Applesoft leases text and lores, both
hi\-res pages and AUX together\. The final nonempty text rows are replayed
on the restored shell console after file execution or an interrupt\.
EXIT restores the previous console without replaying the BASIC session\.
Run video to inspect availability\.

In 80 columns, AUX $0400\.\.$07FF holds the even columns and MAIN holds
the odd columns\. The gate swaps the host text into AUX $BC00\.\.$BFFF
before entering BASIC\. It reverses the exchange on scheduler passes
and exit\. For ordinary file commands the kernel runs directly in AUX0
with the host stack and Language Card\. The gate transfers the request,
reply and saved host text outside the visible pages\. LOAD and SAVE move
only program pages across the banks\. Both halves of the visible screen
stay mapped\. For /tmp and /ram the gate redirects individual blocks
to their saved AUX0 pages on disk or in RAMWorks\. Other banks remain
accessible through a 512\-byte transfer buffer\. File commands no longer
exchange the entire guest for these paths\.

With at least 16 auxiliary banks the gate caches the resident image,
V7 writer &#40;12 frames&#41;, and the last foreign writer and directory
indexer in RAMWorks\. A scheduler pass invalidates the cache before
reusing the workspace\. The small bridge still loads from disk\.
V7 searches for free inodes from the high end of each volume,
avoiding the installed files when creating a staging file\.

IRQ entry saves 80STORE and clears it before
executing the kernel in AUX\. Return restores the previous mapping\.

The application saves AUX0 pages $02\.\.$BF to a private 96\-block area,
including the console, cache and temporary files\. It exchanges MAIN and
AUX0 at $0200\.\.$AFFF through a gate mirrored at $B000\. The primary kernel
zero page, stack and Language Card remain in MAIN\. ALTZP selects the
guest zero page, stack and Language Card\. The guest sees its own MAIN
text page at $0400 and graphics at $2000 and $4000\. No Apple firmware
is shipped\. At launch the IIe Enhanced ROM is copied into AUX Language
Card RAM\. The loader checks the patch sites, limits HIMEM to $AC00,
and hooks the statement dispatcher, monitor input and WAIT\.

The interrupt bridge temporarily exposes the slot ROMs, switches to the
kernel stack and runs the existing interrupt vector in AUX\. A timer tick
accounts for time\. Process dispatch occurs cooperatively after 256 polls
when background work is pending, including without a timer\. The gate
temporarily returns the kernel to MAIN, saves guest pages in a second
96\-block area, restores the normal AUX image, runs the existing scheduler,
then reverses the exchange\. With at least 16 detected AUX banks &#40;1 MiB
RAMWorks&#41;, both images live in 15\-block windows at $0200\.\.$1FFF in
logical banks 2\.\.7 and 9\.\.15\. This leaves bank 1 for scheduler scratch,
bank 8 for tmpfs metadata and leaves higher banks available\. If jobs are
pending, the loader also tries to preload 20 PROC, PROCEX and GUARD
blocks into bank 2 at $2000\.\.$47FF\. The kernel uses that copy only while
the lease flag at $68FF is set\. File reads, background tasks doing I/O
and the initial preload can still access disk\. Smaller machines retain
both private disk snapshots\. Transfers still consume CPU\. Ctrl\-C is checked at
each poll, not inside every ROM routine or disk request\. Keep the system
disk attached\. A failed restore waits for the disk and Return to retry\.

## Network transfer paths

The extended V7 cache reserves 16 slots for the first 1024 disk blocks.
Small configurations use a compact cache. On W5100,
SMB READ batches of 4096 bytes can go into RAMWorks in one kernel call.
The software drivers combine checksumming and copying for NFS and for
eligible direct SMB continuations. Mounted SMB keeps the separate copy.
Small dd transfers incur more system calls per byte.

RAMWORKS V7
-------------------
After mount -a, /bin/tmpboot installs a volatile V7 volume on /tmp when
the boot loader reserves RAMWorks banks. At 128 KiB /tmp stays on root.
At 2 MiB, 23 banks are reserved. 576 KiB remain visible to the system.
The default volume has 2148 sectors of 512 bytes and 510 free inodes.
After format, 2081 sectors are free. Use the following /etc/fstab entry.

    tmpfs /tmp tmpfs rw,size=auto 0 0

size=512K and size=1M select gross capacity. Changing this setting does
not return banks to applications. Use auto for a 1 MiB file. A reboot
discards temporary files. Keep persistent data outside /tmp.

Full sectors can move directly between the caller and RAMWorks through
direct, single and double indirect addresses. V7 handles partial sectors,
new branches and free list refills. The root superblock is saved in AUX
during a RAM transaction and restored before returning to the caller.
Use wget -O /dev/null to measure HTTP without file storage.

## Object format

### Executable format

The 65C02 `a.out` header contains eight little\-endian 16\-bit words\. In order, they hold the octal magic `0407`, code size, data size, BSS size, symbol table size, entry point, relocation field and flags\. The format is specific to the 265BSD ABI\.

|Flag                |Loader action                                         |
|--------------------|------------------------------------------------------|
|`A_PROC`            |Create a BRK process context                          |
|`A_RELOC`           |Apply relocations before execution                    |
|`A_CALL`            |Call the command through the kernel service table     |
|`A_CALL + A_BANKED` |Install a resident runtime and load code into RAMWorks|
|`A_NET` or `A_SHELL`|Select network or shell services                      |
|`A_VM`              |Load the runtime for the older `c4` compiler          |

A banked executable reserves `$8000–$8FFF` for the runtime, shared variables and entry points\. The active code module occupies up to 12 KiB at `$9000–$BFFF`\. Some passes reserve part of that window for buffers\. The executable on disk can be much larger than the active module\.

## Console manual

Log in at the console, then use `id`, `pwd`, `ls -la`, `df -h` and
`mount` to check the session. Use `man` followed by a command name to
read its manual. File names on V7 are limited to fourteen characters per
component. Use `./program` to run a binary in the current directory.

See [accounts](TECH.md#console-login), [editors](editor.md), [storage](TECH.md#storage),
[networking](NET.md) and [programming tools](LANGUAGES.md#native-compilers).

## Shell and console

Interactive shells refresh three shell variables at line entry and submission\. The default environment exports COLUMNS, LINES and TERM\. BRK 54 with argument 0 returns columns and rows at $9F80 and $9F81\. Argument 1 takes a zero\-based row and column in the same bytes and rejects off\-screen coordinates\. The libc wrapper accepts descriptors 0 through 2 for the shared console and reports zero pixel dimensions\. There is no SIGWINCH\.

The interactive shells share line editing and history\. Typing over existing text replaces one character at a time and typing at the end appends characters\. Ctrl\-P and Ctrl\-N recall commands, Ctrl\-A and Ctrl\-E move to the ends of the line, and Tab completes names\. Within a name, a unique match replaces the remaining component and keeps the following path and arguments\. The native cursor highlights the character under it\. Ctrl\-K and Ctrl\-O delete to the end of the line\. At the end of a line, Ctrl\-K retains the Apple keyboard’s up\-arrow function\.

Ctrl\-D on an empty line leaves the current shell\. A nested shell returns to its caller\. Leaving the main shell ends the console session and triggers a restart by `init`\.

### Native curses

The library provides immediate\-mode output on one screen\. There is no window tree, terminfo database, color API or deferred refresh\. `getch` reads the console\. `refresh` and `endwin` require no screen\-buffer copy\. Link with `cc -c demo.c` followed by `cc -o demo demo.o -lcurses`\. The same routines are available through libc for single\-source builds\.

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

The tests in `tests/console-current.py` compile and execute a native program\. `tests/devices-current.py` drives simulated slot ROMs, registers and socket rings\. These tests do not verify electrical timing, analog video output, firmware variants or a physical network connection\.

## Command search and games

Both shells start with PATH=/bin:/usr/bin:/usr/local/bin\. Use Tab to
complete a command\. Optional programs live in /usr/local/bin\. Data files
for the games are under /usr/games\. Press Escape to leave a game\.

```
echo $PATH
ls /usr/local/bin
arithmetic + 12
quiz state capital
man backgammon
```

The process loader, the foreground loader and the pipe classifier
share findCommand in kernel\-src/hw\.s\. A slash bypasses PATH\. The final
variable slot holds PATH outside the scheduler scratch area\. The value
can contain up to 42 characters\. After the listed directories, a bare
name still falls back to the current directory for native build scripts\.
Use explicit paths in untrusted working directories\. A new console
shell gets the default PATH on respawn\.

Games are cross\-built as individual 65C02 a\.out commands\. They need no
host process at run time\. The V7 reference files are in contrib/v7/games\.
The active ports and console adapter are in x80/games\.

- fish retains the V7 card logic and corrects the order of the mark arguments\.
- backgammon uses compact move records and examines up to 128 candidates\.
  It retains the V7 human move interface including voluntary passes\.
- arithmetic retains operand weighting\. Enter q for counts\. Timed scores
  and floating point averages are omitted\.
- fortune uses integer reservoir sampling\. hangman uses a 3866\-word
  subset of the V7 dictionary and accepts a custom word list\.
- quiz keeps the V7 answer grammar, including optional text and alternatives\.
  The supplied tables reflect 1979\. The original index entry pointing
  outside the distribution to a private German file has been removed\.
- chess uses V7 center weights with a new one\-ply 65C02 engine\. The
  PDP\-11 search routines, book, saved games and draw rules are absent\.
- lantern is an original exploration game\. V7 wump is not included\.
