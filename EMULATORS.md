# Emulator notes for 265BSD 0.17.4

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

Each case starts with a private copy of 265bsd.po and 64 auxiliary banks. The suite returns a nonzero exit status for any failure. The reported compatibility results were obtained under Linux. The full-copy option runs the actual 65C02 copy loop.

The distributed 265bsd.po contains the host-built toolchain. The replay command creates native-test.po from the eight guest-built programs in tests/native-current/. For a self-build, use a fresh output directory and allow several hundred MiB of temporary disk space. These longer tests accelerate memory copies while interrupts are masked.

```sh
passes="pcc pcc1 pcc2 pcc16 pccg16 pccpack pccw pccx"
python3 tests/replay-current.py "$PWD/deps" $passes --image native-test.po --fast-copy
BSD65_BOOT=native-test.po sh tests/bootstrap-current.sh "$PWD/deps" cycle-current
python3 tests/verify-current.py cycle-current
python3 tests/replay-current.py "$PWD/deps" $passes --from-dir cycle-current --image rebuilt.po --fast-copy
python3 tests/verify-current.py cycle-current rebuilt.po
```

The last two commands install the new programs into a separate image, compile and run three probes, run fsck and check the installed files. Expect `STAGE PASS` and eight `IDENTICAL` lines from the final verification. The checker also verifies that `/bin/cc` and `/bin/pcc` share an inode. Use an empty output directory and unused image names for each run.

### Verify a second self-build

The initial guest binaries in `tests/native-current/` are bootstrap tools. Five differ from the reference binaries. The first generation must match `tests/reference-current.sha256`. Use the first generation to compile a second generation and compare both sets directly.

```sh
BSD65_BOOT=rebuilt.po sh tests/bootstrap-current.sh "$PWD/deps" repeat-current
python3 tests/verify-current.py repeat-current rebuilt.po
for name in $passes; do
    cmp "cycle-current/$name.bin" "repeat-current/$name.bin" || exit 1
done
```

## MAME

The reference profile targets MAME 0.289 and apple2ee. Set MAME to the executable path and ROMDIR to the external ROM directory. The script reuses an existing work.po. Never open the same writable image in two instances.

```sh
export MAME="$(command -v mame)"
export ROMDIR="$HOME/roms"
"$MAME" -version
"$MAME" apple2ee -listslots
test -e work.po || cp 265bsd.po work.po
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
