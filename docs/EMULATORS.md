# Emulator setup

Use a fresh writable disk for each test. Keep the original image as a backup.
Press Escape to skip the boot logo. The login prompt has an underscore cursor.
Password input is hidden. Run `id`, `cards` and `df /tmp` after login.

## Apple2js

Select an enhanced Apple //e. Attach a copy of the supplied disk as the
first SmartPort hard disk and reset the machine. Keep the boot logo on
the root volume. For floppy access, see [Disk II](TECH.md#disk-ii).

## MAME

Extract the archive into a fresh directory. On first use the launcher
copies the supplied disk to work.po. Set MAME to the executable and ROMDIR to the directory containing the ROMs.
The launcher uses the apple2ee machine. BOOTi reads boot/START.PO and the
Lua bridge in tools/mame opens work.po. Move an old working copy aside
before testing another image. Never open one writable disk twice.

```sh
export MAME="$(command -v mame)"
export ROMDIR="$HOME/roms"
./mame-run.sh
```

Use `BSD65_NATIVE=1 ./mame-run.sh` for the base memory card without TransWarp.
Select the TUN/TAP interface for the Uthernet card in the emulator's network
settings. See [Networking](NET.md) for the guest commands.

The launcher starts the emulated keyboard in lowercase mode. The Lua
bridge toggles only the Apple II Caps Lock key when needed. It leaves the
host keyboard unchanged. Run `BSD65_CAPS=1 ./mame-run.sh` to keep the
initial MAME setting. Keep /etc/bootlogo.rle on its original V7 blocks.

The default profile uses a 960 × 720 window, RAMWorks III, Mockingboard in slot 1, TransWarp in slot 2, TimeMaster II H.O. in slot 4, Uthernet in slot 5 and BOOTi in slot 7. Slot 6 is free. The Lua disk bridge maps work.po to the root disk, prodos.po to the second disk, and hd3.po through hd9.po to additional drives. Virtual floppy names include fds6d1.po and fds6d2.po.

```sh
MOCKINGBOARD=0 UTHERNET=0 sh mame-run.sh
EVENTTIMER=poll sh mame-run.sh
MOCKINGBOARD=0 EVENTTIMER=mouse MOUSE_HZ=60 sh mame-run.sh
RTC=nsc DISKII=2 sh mame-run.sh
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
