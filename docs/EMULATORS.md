# Emulator notes for 265BSD 0.25

See the project README for the system overview. Run host commands from the repository root (265bsd).

## Apple2js

The Node.js test harness uses the TypeScript sources of Apple2js and cpu6502. The reference revisions are listed below. Use a fresh deps directory.

```sh
mkdir deps
git clone https://github.com/whscullin/apple2js.git deps/apple
git -C deps/apple checkout ee0aed25f73c69d0245e86a2a5fccb3324c3056c
git clone https://github.com/whscullin/cpu6502.git deps/cpu
git -C deps/cpu checkout dca469ab95e38a3fa1a63e95be2f65aa155dc86d
npm install --prefix deps typescript@5.8.3
ln -s node_modules/typescript deps/ts
export PYTHONPATH="$PWD"
python3 tests/kr-current/run.py deps --full-copy
```

Each case starts with a private copy of 265bsd-025.po and 64 auxiliary banks. The suite returns a nonzero exit status for any failure. The reported compatibility results were obtained under Linux. The full-copy option runs the actual 65C02 copy loop.

### Rebuild PCC twice

The distribution image contains the host-built seed. All subsequent
compilation, assembly, splitting and linking run inside the guest.
Use new output directories and image names. The build harness accelerates
the masked two-page copy loop. The K&R tests below execute it on the CPU.

```sh
set -e
deps=$PWD/deps
passes="pcc pcc1 pcc2 pcc16 pccg16 pccpack pccw pccx"
BSD65_BOOT=265bsd-025.po sh tests/bootstrap-current.sh "$deps" first
python3 tests/replay-current.py "$deps" $passes --from-dir first --image first.po
BSD65_BOOT=first.po sh tests/bootstrap-current.sh "$deps" second
python3 tests/replay-current.py "$deps" $passes --from-dir second --image second.po
python3 tests/compare-current.py first first.po second second.po
python3 tests/verify-current.py second second.po
python3 tests/kr-current/run.py "$deps" --image second.po --full-copy
python3 tests/kr-current/run.py "$deps" --image second.po --full-copy --cases-dir tests/kr-extra
```

Each replay installs eight files and checks three sample programs and fsck.
The comparison reads both installed toolchains and compares the complete
executables. The separate reference check uses SHA-256.

## MAME

To use a Phasor in slot 1 instead of the default Mockingboard, start with a fresh working copy of the 0.25 disk.

```sh
PHASOR=1 EVENTTIMER=via sh run.sh
```

This selects `-sl1 phasor`. The slot must be free of an RTC. MAME starts the card in compatible mode. Check `cards`, `dmesg` and `systat -irq -1` for the selected timer. The expected compatible label is `Mockingboard/Phasor`. The option selects a card without forcing native mode.

The Apple2js register tests run with `sh tests/phasor-current.sh "$PWD/deps"`. They model native and compatible address selection, a silent IRQ line and a mirrored VIA.

The reference profile targets MAME 0.289 and apple2ee. Set MAME to the executable path and ROMDIR to the external ROM directory. The script reuses an existing work.po. Never open the same writable image in two instances.

```sh
export MAME="$(command -v mame)"
export ROMDIR="$HOME/roms"
"$MAME" -version
"$MAME" apple2ee -listslots
test -e work.po || cp 265bsd-025.po work.po
sh run.sh
```

The default profile uses a 960 × 720 window, RAMWorks III, Mockingboard in slot 1, TransWarp in slot 2, TimeMaster II H.O. in slot 4, Uthernet in slot 5 and BOOTi in slot 7. Slot 6 is free. The Lua disk bridge maps work.po to the root disk, prodos.po to the second disk, and hd3.po through hd9.po to additional drives. Virtual floppy names include fds6d1.po and fds6d2.po.

```sh
MOCKINGBOARD=0 UTHERNET=0 sh run.sh
EVENTTIMER=poll sh run.sh
MOCKINGBOARD=0 EVENTTIMER=mouse MOUSE_HZ=60 sh run.sh
RTC=nsc DISKII=2 sh run.sh
```

The in-guest smoke test below should print 4 1 210 9 on the last line.

```sh
cards
systat -irq -1
uptime
ps aux
df -h
cd /tmp
cc -o wide /usr/src/pcc/wide.c
./wide
```

## Heap regression

From the repository root, run `PYTHONPATH=. python3 tests/memory-current.py /path/to/deps` with the Apple2js test dependencies. The runner compiles two programs on a private disk with 64 auxiliary banks. It boots their binaries with 1, 4, 5, 16 and 64 auxiliary banks, counts overlay reads and RAMWorks page transfers inside BRK 70 and checks the heap, RAMWorks, swap and root filesystem. The 64-bank run also tests heap recovery after C4. Set `FAIL_PRELOAD=1` for the injected read failure test. The tests never write to the distributed image.
