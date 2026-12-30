# Applesoft on 265BSD

`/bin/applesoft` runs the Apple //e Enhanced ROM interpreter on the
65C02. It uses the local keyboard and display. The base configuration
needs 128 KiB and a writable system disk. No expansion card is required.
The installed reference is `/usr/local/265BSD/APPLESOFT.TXT`.

## Start a session

From the shell, enter `applesoft` for the 40-column prompt or run a file
directly with `applesoft /usr/local/applesoft/CURVE.BAS`. The interpreter
needs exclusive foreground access. Pipes, redirected I/O and remote
terminals cannot own the display. Use `video` to check the lease.

`/bin/basic` and `/bin/applesoft` are hard links to the same executable.
For example, `basic /home/game/START.BAS` starts with PREFIX /home/game.
Relative file operations then find resources beside the program.
The shell keeps its own current directory.

At the direct prompt, Backspace, Delete and Left erase one character.
Right restores an erased character until new text replaces it. Up and
Down do not insert control bytes. Ctrl-X erases the input line. The
editor keeps a line buffer independent of the 40/80-column display.
Program input through INPUT and GET retains ROM behavior.

CLEAR resets variables and execution state while keeping numbered lines.
Use NEW to discard the current program. HOME clears the text display.

At the BASIC prompt, try the following commands. Omit the prompt character.

    PREFIX /usr/local/applesoft
    CAT
    LOAD HANOI.BAS
    LIST
    RUN
    EXIT

In interactive mode END returns to the prompt. EXIT at the prompt returns
to the shell and restores the previous console. In file mode reaching the
prompt ends the session and replays the final text rows. Ctrl-C interrupts
the entire session, with shell status 130. The keyboard is polled between
statements, during keyboard input and inside WAIT. A disk request or a
long ROM routine may delay interruption.

## Commands from a program

The output vector (CSW) recognizes Ctrl-D, collects up to 127 command
characters and executes on carriage return. Omit the final semicolon.
A trailing semicolon keeps collecting output until the next CR. The hook
also sees ordinary output containing Ctrl-D. An excessive command length
or an embedded NUL terminates the session as a restricted operation.

    10 D$ = CHR$(4)
    20 PRINT D$;"PREFIX /home"
    30 PRINT D$;"PREFIX"
    40 PRINT D$;"SAVE DEMO"
    50 PRINT D$;"CAT"
    60 END

To start another program, use a separate launcher. The target must exist.

    10 PRINT CHR$(4);"PREFIX /usr/local/applesoft"
    20 PRINT CHR$(4);"RUN CURVE.BAS"

The eight commands below also work directly at the prompt. Command names
are case-insensitive. Separate the verb and argument with a space.
Use a path relative to PREFIX or an absolute VFS path.

- `PREFIX directory` changes the BASIC session directory. `PREFIX` prints
  it. Interactive sessions inherit the shell directory. The shell's own
  directory never changes.
- `CAT [directory]` and `CATALOG [directory]` list entries, continuing
  across reply buffers. DIR marks directories and BAS marks files with
  Applesoft type metadata. An unmarked V7 file can still be valid BASIC.
- `SAVE file` stores the current tokenized program, prints SAVED on
  success and continues execution. Variables and the current line of
  execution are not saved.
- `LOAD file` replaces the program, clears variables and abandons the
  calling statement and any GOSUB frames. In interactive mode use LIST
  or RUN at the new prompt. In file mode LOAD ends the session.
- `RUN file` loads and starts the target at its first line. There is no
  return to the caller. PREFIX survives the change. Bare RUN restarts
  the current program, so issuing it unconditionally in a loop repeats
  indefinitely. At the direct prompt RUN followed by a line number uses
  ROM semantics. Quote paths starting with a digit there. Through Ctrl-D,
  a numeric argument is a filename.
- `BLOAD` and `BSAVE` transfer screen bytes as described below.

EXIT is prompt-only. Inside a program use PRINT CHR$(4) for file
commands. The cassette LOAD and SAVE tokens are disabled. The hook
does not implement a general DOS command processor, BRUN or shell escapes.

## Sequential text files

Seven additional commands are available through `PRINT CHR$(4)`. They
are not BASIC keywords. Use numbered lines for redirection. Returning
to the prompt restores console I/O. To try the example, use a scratch
directory where NAMES and LISTING do not exist. WRITE truncates an
existing file and DELETE removes it.

    10 D$ = CHR$(4)
    20 PRINT D$;"OPEN /tmp/NAMES"
    30 PRINT D$;"WRITE /tmp/NAMES"
    40 PRINT "ALICE"
    50 PRINT D$;"CLOSE /tmp/NAMES"
    60 PRINT D$;"APPEND /tmp/NAMES"
    70 PRINT "BOB"
    80 PRINT D$;"CLOSE"
    90 PRINT D$;"RENAME /tmp/NAMES,/tmp/LISTING"
    100 PRINT D$;"READ /tmp/LISTING"
    110 INPUT A$
    120 INPUT B$
    130 PRINT D$;"CLOSE"
    140 PRINT A$;" AND ";B$
    150 PRINT D$;"DELETE /tmp/LISTING"

The displayed result is ALICE AND BOB. The redirected PRINT statements
do not appear on screen. Issue CLOSE before displaying results.

- `OPEN path` opens an existing file or creates an empty one. Opening an
  already open file rewinds it. No data is truncated by OPEN.
- `CLOSE path` releases one channel. `CLOSE` releases all four. An
  ordinary return to the prompt ends redirection but keeps channels
  open. EXIT releases the session.
- `READ path` selects input for INPUT and GET. It opens an existing
  file if needed. INPUT uses the ROM parser, including its rules for
  commas, quotes and numbers. GET returns one character at a time.
  Selecting a previously open file resumes at the next unread byte.
- `WRITE path` creates or truncates the file immediately and directs
  subsequent PRINT output there. Use APPEND to keep existing text.
- `APPEND path` opens or creates a file and starts at its current end.
  It does not insert a newline before the first byte.
- `DELETE path` removes a closed writable file.
- `RENAME old,new` on V7 moves a closed file within one volume. An existing
  destination is rejected. This uses link followed by unlink. A crash
  between the two may leave both names.

Four channels share one active direction. Starting any Ctrl-D command
ends the preceding redirection. Output is flushed on a full 80-byte
buffer, the next command or normal program completion. CLOSE explicitly
before switching programs. WRITE is not atomic. A full volume or power
loss can leave a partial file. Choose dedicated data files. V7 cannot
distinguish arbitrary data from program files by name.

Input accepts CR, LF and CRLF, including across buffer boundaries.
GET sees a carriage return for a line ending. Use a final line ending
when reading complete records with INPUT. Output uses seven-bit bytes
and LF on V7. Use BLOAD and BSAVE for raw screen bytes. There are no
byte offset, slot or drive options. Commas separate
RENAME arguments and cannot be part of a text filename.

## Random access and POSITION

These commands are sent through PRINT CHR$(4). For example, write
records 4 and 0, replace record 0 and read the records in reverse order.
Use a scratch file for the example.

    10 D$ = CHR$(4)
    20 PRINT D$;"OPEN /home/TEST,L128"
    30 PRINT D$;"WRITE /home/TEST,R4"
    40 PRINT "FIFTH"
    50 PRINT D$;"WRITE /home/TEST,R0"
    60 PRINT "FIRST"
    70 PRINT D$;"POSITION /home/TEST,R0"
    80 PRINT D$;"WRITE /home/TEST"
    90 PRINT "NEW"
    100 PRINT D$;"READ /home/TEST,R4"
    110 INPUT A$
    120 PRINT D$;"READ /home/TEST,R0"
    130 INPUT B$
    140 PRINT D$;"CLOSE"
    150 PRINT A$;" ";B$

Expected output is `FIFTH NEW`.

- `OPEN path,L128` sets the record length in bytes for this channel.
  Supply the same length on every reopen. It is not stored in the
  directory. Opening without L returns to sequential mode.
- `READ path,R4` and `WRITE path,R4` start at byte 512 with L128.
  Record numbers start at zero. WRITE updates only the bytes emitted,
  including the line ending. It preserves other records and any unused
  tail of the old record. Finish each text value with a line ending.
- `POSITION path,R4` sets the cursor without redirecting the console.
  Follow it with READ or WRITE without R to use that cursor. With a
  sequential OPEN, POSITION instead skips R lines relative to the
  current cursor. The default is one line. CRLF counts as one ending.
- Use decimal values. L must be positive and the complete selected
  record must fit within 65535 bytes. Gaps are zero-filled. Reading
  unwritten space or past the record reports end of data. A flush that
  crosses a record boundary reports `?RECORD OVERFLOW`. Earlier flushes
  may have succeeded. APPEND is sequential only.
- On V7, ProDOS and Apple DOS, the same interface applies. ProDOS uses
  ordinary sequential TXT files with explicit byte offsets. It does
  not import ProDOS random files with nonzero auxiliary types.
  In-place updates preserve the file size and allocation on dense files.
  A high record number can require significant space and time.

### Writable ProDOS and Apple DOS text files

In addition to V7, /tmp and /ram, text commands work on ProDOS and DOS
3.3 images mounted with `-o rw`. See the mount examples below. Use an
empty directory or choose unused names for this example. WRITE truncates
LOG immediately. Change /pro to /dos to run it on Apple DOS.

    10 D$ = CHR$(4)
    20 PRINT D$;"PREFIX /pro"
    30 PRINT D$;"OPEN LOG"
    40 PRINT D$;"WRITE LOG"
    50 PRINT "ALPHA"
    60 PRINT D$;"CLOSE"
    70 PRINT D$;"APPEND LOG"
    80 PRINT "BETA"
    90 PRINT D$;"CLOSE"
    100 PRINT D$;"RENAME LOG,DIARY"
    110 PRINT D$;"READ DIARY"
    120 INPUT A$: INPUT B$
    130 PRINT D$;"CLOSE"
    140 PRINT A$;" ";B$

The result is `ALPHA BETA`. To remove the file after checking it, enter
`PRINT CHR$(4);"DELETE DIARY"` at the same prefix.

- ProDOS writes sequential TXT ($04, auxiliary type zero) with CR line
  endings. Only dense seedling and sapling files are supported.
- Apple DOS writes unlocked T files with the high bit set, including $8D
  for CR. DELETE marks the catalog entry as deleted and returns its
  track/sector lists and data sectors to the VTOC.
- Close files before DELETE or RENAME. RENAME updates the native entry
  in the same directory and refuses an existing destination. Use names
  of up to 14 characters starting with a letter, followed by letters,
  digits or periods. Apple DOS also accepts underscores. New names are
  uppercase. These rules apply inside Applesoft.
- Output is buffered in 80-byte chunks. An overwrite within EOF updates
  only the affected ProDOS blocks or DOS sectors and the DOS index pages.
  Writes spanning two units are not atomic. A failed transfer can leave
  a partial edit. Remount after a media error to refresh the DOS index.
  Growth, truncation and sparse DOS holes use the replacement path.
  Allow room for both copies when extending a file.
  Long appends can be slow. The stream is limited to 65535 output bytes
  or the lower volume limit. A complete WRITE session is not atomic.
  A failed flush can leave an earlier prefix of the file on disk.
  Native media errors can report `?TEXT I/O ERROR`.

Device nodes, directories and executables cannot be text streams.

### End of file and errors

A short example for an existing file with one name per line:

    10 D$ = CHR$(4)
    20 ONERR GOTO 100
    30 PRINT D$;"READ /home/NAMES"
    40 INPUT A$
    50 N = N + 1
    60 GOTO 40
    100 E = PEEK(222)
    110 PRINT D$;"CLOSE"
    120 IF E = 5 THEN PRINT N;" RECORDS"
    130 IF E <> 5 THEN PRINT "ERROR ";E

The text adapter prints a diagnostic. With ONERR enabled, PEEK(222)
reports 1 for exhausted channels, 5 for end of data, 6 for a missing
file on READ, 10 for a non-writable target and 8 for other stream
errors. This is a subset of DOS error handling. Without ONERR a failed
command can leave the console active and the next statement can run.
An interrupted refill or flush cannot resume the pending INPUT or PRINT.

## Files and mounts

Use the shell to mount media before entering BASIC. For example, with
two different devices and existing writable images:

    mkdir /pro
    mkdir /dos
    mount -t prodos -o rw /dev/hd2 /pro
    mount -t dos33 -o rw /dev/fds6d2 /dos
    applesoft

Omit `-o rw` for read-only access. Apple DOS requires a standard 35-track,
16-sector image. Physical Disk II writes are unsupported. Exit BASIC and
unmount before changing media. See TECH.md for disk layout and checks.

Each component prefers an exact name, then a unique case-insensitive
match. Ambiguous names fail. The internal path buffer is 96 bytes
including the terminator. Keep filenames within 14 characters. Apple DOS
writes require a leading letter, then letters, digits, periods or
underscores. Use double quotes around a complete path if needed.
Program files must contain linked, ascending Applesoft lines based at
$0801 and a zero end link. The upper file size check is $A300 bytes.
Leave space for variables, strings and graphics. ASCII listings and
Integer BASIC are unsupported.

- V7 stages and verifies the replacement before publishing a directory
  entry. Allow room for both copies. Atomic publication assumes atomic
  512-byte writes. Hard links retain the old inode. A crash can leave a
  temporary file or orphan. Run fsck after a crash.
- ProDOS SAVE writes BAS ($FC) with auxiliary type $0801. BSAVE writes
  BIN ($06) with the start address. Replacement requires free space,
  compatible type and write access.
- Apple DOS SAVE writes an A file with a length header. BSAVE writes a
  B file with address and length. The VFS hides these headers on reads.
  Both foreign filesystems refresh the mounted index after saving.
- /tmp and /ram use the same path interface. Treat temporary storage
  as volatile. Use a persistent volume for programs to keep.

## Screen transfers

    BSAVE /tmp/picture,A$2000,L8192
    BLOAD /tmp/picture,A$4000

    10 HGR
    20 R = 1
    30 GOSUB 1000
    40 END
    1000 REM DISPLAY ROOM
    1010 D$ = CHR$(4)
    1020 PRINT D$;"BLOAD IMG/ROOM";R;",A$2000"
    1030 RETURN

Select the display mode before loading. A is the required start address.
L is a positive byte count, required for BSAVE. BLOAD defaults to the
entire file and can read a shorter prefix. Use decimal or $hex. B0 is
MAIN and B1 selects AUX text page 1. No other banks are accessible.

- $0400-$07FF, MAIN or AUX, text and lores page 1, 1024 bytes each.
- $0800-$0BFF, MAIN, text and lores page 2. BLOAD rejects overlap with
  the program, which normally starts at $0801.
- $2000-$3FFF and $4000-$5FFF, MAIN, HGR and HGR2, 8192 bytes each.
  A transfer can span both consecutive HGR pages. Double hi-res is
  unavailable because the kernel occupies AUX graphics memory.

For 80 columns, save the odd and even columns separately:

    BSAVE /tmp/odd,A$400,L1024,B0
    BSAVE /tmp/even,A$400,L1024,B1
    BLOAD /tmp/odd,A$400,B0
    BLOAD /tmp/even,A$400,B1

These are raw memory transfers including screen holes. They do not
restore the cursor, mode or palette. Typing commands changes text
memory. The two halves are captured at different times. HGR and HGR2
can themselves overwrite program data or variables in their pages.

## Keyboard, monitor and memory access

PR#3 selects 80 columns and enables the block cursor immediately.
PR#0 selects 40 columns and restores plain input. Both clear the
window. IN#3 re-enables the local 80-column keyboard cursor. IN#0
restores ordinary keyboard input without changing the display width.
These selectors work as BASIC statements. Other slot numbers are
restricted. They do not execute arbitrary slot firmware.

The CALL hook accepts only the following monitor routines:

    CALL -936    $FC58  HOME    Clear the active window
    CALL -868    $FC9C  CLREOL  Clear to end of line
    CALL -626    $FD8E  CROUT   Carriage return
    CALL -198    $FF3A  BELL    Ring the bell
    CALL -1223   $FB39  SETTXT  Text mode
    CALL -1216   $FB40  SETGR   Mixed lores graphics

PEEK and WAIT may read below $C000. POKE may write $0400-$ABFF.
The following I/O addresses are also permitted:

- $C000 keyboard and $C061-$C067 buttons and paddles, read only.
- $C010 keyboard strobe, $C030 speaker and $C050-$C057 display
  switches, read or write. Reads may have hardware side effects.

Other addresses through these hooks, other CALL targets, SHLOAD,
HIMEM:, LOMEM:, RECALL, STORE, ampersand extensions and cassette
LOAD/SAVE end the session with a restricted operation. Use trusted
programs. A 65C02 has no MMU. The hooks do not protect BASIC from
its own POKEs or isolate all ROM behavior.

## ROM, banks and scheduling

The launcher copies the Enhanced IIe ROM into AUX Language Card RAM,
checks patch sites and installs its traps in that copy. The distribution
does not include Apple firmware. HIMEM is capped at $AC00. The top 1 KiB of the
former guest area holds code at $AC00-$ADFF, channel state starting at $AE00
and a shared transfer buffer at $AFB0. The KSW hook supplies characters
and CSW collects output without a bank switch per character. BASIC runs
in MAIN with its own zero page and stack selected through ALTZP. The
kernel uses AUX0 with its original MAIN zero page, stack and Language
Card. A mirrored gate at $B000 switches contexts. The saved host text
uses AUX $BC00-$BFFF while BASIC owns the even columns.

IRQ entry saves 80STORE and slot ROM state before dispatching the kernel
interrupt vector. Timer ticks account for time. Background work runs
cooperatively after 256 polls when runnable jobs exist, even without
a timer. Scheduling temporarily restores the host mapping. With fewer
than 16 auxiliary banks the system uses two private 96-block disk areas
for snapshots. From 16 banks onward it uses RAMWorks windows in banks
2-7 and 9-15. Bank 1 is scheduler scratch and bank 8 holds tmpfs metadata.

File callbacks run in AUX0. Transfers move individual pages or blocks,
including /tmp and /ram. RAMWorks caches the resident image, V7 writer,
foreign writer and indexer. A scheduler pass invalidates that cache.
The bridge and ordinary VFS I/O can still require disk access.

Successive text operations can share a single loaded overlay. On an
empty reply the gate saves the host stack pointer, returns to BASIC
and resumes the pending handler at the next text request. IRQ entry
uses the current host stack. A scheduler turn, EXIT, Ctrl-C or a
different command unwinds this path first. A native flush can pass
control directly to the ProDOS or DOS writer. A writable text marker
in the temporary mount index avoids an extra writer load at selection.
The writer checks the live medium, file type and allocation before
writing. A failed flush can therefore still report a media error at
CLOSE. Always check errors and explicitly close files.

## Diagnostics

File errors are printed as text. A failed lookup or invalid LOAD leaves
the current program in place. Only the text adapter implements the ONERR subset above. Code following a failed command can still run.

- ?FILE NOT FOUND or ?AMBIGUOUS OR INVALID PATH: verify PREFIX and CAT.
- ?NOT AN APPLESOFT PROGRAM: check the tokenized format and line links.
- ?SAVE ERROR: check space, write access, type and filename.
- ?INDEX ERROR: the write may have succeeded. Check the mounted index
  before retrying.
- ?CHECK V7 DISK: check the volume before attempting another save.
- ?SCREEN I/O ERROR: check file size, address, length, bank and overlap.
  A media error during BLOAD may leave a partial image.
- ?UNKNOWN COMMAND: check the command following Ctrl-D.
- A snapshot failure can terminate the session. Keep the system disk
  attached. A failed restore waits for the disk and Return to retry.

## Bundled programs and tests

Use PREFIX /usr/local/applesoft and CAT. The installed files are tokenized.
Use their full names, including .BAS. For example, RUN curve.bas works
inside Applesoft. In either shell, type ls /usr/local/applesoft/CURVE.BAS
with the exact case. The applesoft executable resolves its own arguments.

    BENCH.BAS     CLOCK.BAS     COLORS.BAS     CURVE.BAS
    HANOI.BAS     HANOI2.BAS    HEXAPAWN.BAS   HGR2.BAS
    LIFE.BAS      LUNAR.BAS     MANDEL.BAS     MAZE.BAS
    PRIME.BAS     QUEENS.BAS    RANDOM.BAS     SIERPINSKI.BAS
    SORT.BAS      SPIRO.BAS     STARS.BAS

RANDOM loops until Ctrl-C. COLORS and HGR2 each wait for two keys.

For the Apple2JS harness, pass the dependency directory to
`tests/apple-current.py`. Use BANKS=1 or BANKS=64 and one test flag
at a time. RECORD_TEST=1 checks fixed records and sequential POSITION.
TEXT_TEST=1 covers text channels, EOF and file operations.
CTRL_TEST=1 covers command chaining and catalog pagination.
SCREEN_TEST=1 checks video ranges. SAVE_TEST=1 and DOS_TEST=1 check
mounted filesystems and persistence after reboot.

EDIT_TEST and CLEAR_TEST cover the prompt. ARG_TEST exercises basic and
relative writes. PATCHCOST in SAVE_TEST, DOS_TEST and RECORD_TEST counts
65C02 cycles, mounted media reads and writes, then boot disk reads and
writes from RUN to the next prompt. The benchmark opens a 518-byte file,
overwrites four bytes at offset 256 and closes it.

For a two-pass profile, set PATCH_PROFILE=1 with one test flag per run.
Use BANKS=1 for 128 KiB and BANKS=64 for 4 MiB RAMWorks. For example:

    PATCH_PROFILE=1 BANKS=1 SAVE_TEST=1 python3 tests/apple-current.py "$deps"

Use RECORD_TEST for V7, SAVE_TEST for ProDOS and DOS_TEST for Apple DOS.
The second RUN uses the same interpreter session. PCPROFILE reports
the bank count, directory, bridge entries and cycles grouped by PC:
guest, kernel below $8000, application and overlays, gate, bridge and
upper buffers, LC and MAIN frame copies, other high memory. The profiler uses
the CPU cycle counter outside the guest. The block bridge does not
simulate mechanical disk latency. RESUME_TEST checks a command change,
EXIT and Ctrl-C with a pending text handler.

The 40-column editor saves the original character before drawing the
inverse space. It restores the character before echoing Return or
moving the cursor. PR#3 retains the separate even/odd cursor handler.
EDIT_TEST checks the raw screen bytes across 40/80/40 transitions.

On the first RUN, full uncached root-volume blocks go directly to the
overlay destination when aligned. The indirect block stays available
for the next lookup. RAMWorks still needs to populate its frames on a
miss. A warm RUN reuses those frames but still transfers their contents
to the execution area. With a fast virtual disk the first RUN can take
longer with RAMWorks. Compare both runs on the same media.

## Mystery House

Run mystery or read man mystery. The launcher builds from the same
Applesoft interpreter and gate with HIGH_BASIC enabled. It starts
/usr/local/applesoft/mystery/LAUNCH.BAS at $4001. The standard basic
and applesoft commands retain their $0801 layout. Running the ProDOS
STARTUP under the standard prompt will not select this layout.

The game uses private disk snapshots on both standard and expanded memory
configurations to preserve its high BASIC program and DATA records.

The host build preserves the supplied program and all 266 HGR files.
It rebuilds the line links, adds an English introduction and embeds
the quoted WORDS records as DATA. The original game logic runs in ROM
Applesoft. WORLD loads at $0800-$1FFF and HGR uses $2000-$3FFF.
The high layout permits binary transfers starting at $0800 up to
$1FFF and the two extra writes POKE 34,20 and POKE 216,0.
SAVE GAME writes 712 bytes to POSITION. RESTORE GAME reads that slot.
Press Ctrl-C to leave. No save is made on exit.

Run MYSTERY_TEST=1 with tests/apple-current.py to check the manual,
intro, yard graphics, LOOK, save, movement, restore and shell return.
