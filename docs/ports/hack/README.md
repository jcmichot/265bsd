# Hack 1.0.3 for 2.65BSD 0.25

Run `hack -F` from the shell on an Enhanced Apple IIe with 4 MiB RAMWorks
and an 80x24 console. The installed command is `/usr/local/bin/hack`.
Use `man hack` for options. Use an accelerated CPU if available. Generating
and drawing the first level can take over a minute at 1 MHz.

## Playing

- Use `hack` for character selection or `hack -K` for a Knight.
- Move with h, j, k, l and y, u, b, n. Use a period to wait.
- Use i for inventory, / followed by a symbol for its meaning and ? for help.
- Use S to save and exit. Run the same command again to resume. A successful
  restore removes the save. Q followed by y quits without saving.
- Use `hack -u alice -F` for a named game. Repeat `-u alice` to resume.
  The first eight characters identify the save. Slash and dot map to underscore.
- Use `hack -s` for the ten best scores. The record file, temporary levels,
  saves, help, data and rumors share /usr/games/hack on the writable V7 disk.

## Source and build

The upstream archive is contrib/hack-1.0.3.tar.gz. See COPYRIGHT and
COPYRIGHT-JF for redistribution terms. The build uses the editable adaptation
in src and reads the text resources and notices directly from the archive.
The list in mp/units names the translation units. The original dungeon,
monsters, objects, combat, movement and command logic execute on the 65C02.

Run `sh rebuild.sh` from the project root for a new disk, or run
`python3 ports/hack/build.py out/bin/hack` to cross-compile only the program.
The host needs the same cc65 tools as the rest of the distribution.
The build copies the shared MP1 backend to a temporary directory, applies
the files in mp, compiles the game, partitions functions, links callbacks
and packages the direct execution pages. Bash uses its own backend unchanged.

The MP1 loader requests its bank allocation on launch. Insufficient memory
returns status 126. Code pages execute from auxiliary banks. Shared writable
state and the cc65 heap use 16-bit addresses. Long message literals live in
messages.json, indexed by word offset and read with hmsg. Edit references
when changing string lengths. The 65C02 ABI uses explicit prototypes, byte
flags for objects and monsters, matching 16-bit level numbers on disk, and
short-read handling for V7. The platform adapter supplies the console, time
and help. Scores use a compact local format.

## Scope

Run one game at a time. Temporary level names are shared. Use only trusted
saves created with the same executable. The original save format contains
in-memory addresses. The heap is finite and large levels or inventories
can exhaust it. Save with S before leaving. Console interrupts do not run
the original Unix hangup handler. Unix mail, shell escapes, job suspension,
wizard mode and terminal highlighting are unavailable. Historical help
includes commands for other builds. No host game process is required.

Run `python3 tests/hack-current.py /path/to/deps` from the project root
with the Apple2js test dependencies. The test boots the release disk in
memory and checks the 128 KiB refusal, Fighter inventory, save, restore,
quit, score readback and filesystem consistency.
