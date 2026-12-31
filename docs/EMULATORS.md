# Emulator setup

Use a fresh writable disk for each test. Keep the original image as a backup.
Press Escape to skip the boot logo. The login prompt has an underscore cursor.
Password input is hidden. Run `id`, `cards` and `df /tmp` after login.

## Apple2js

Select an enhanced Apple //e. Attach a copy of the supplied disk as the
first SmartPort hard disk and reset the machine. Keep the boot logo on
the root volume. For floppy access, see [Disk II](TECH.md#disk-ii).

## MAME

### Getting the ROMs

Run [getrom.sh](../tools/mame/getrom.sh) from the project directory.
It requires unzip and either FreeBSD's fetch or curl. Only download
firmware you are entitled to use.

    export ROMDIR="$HOME/roms"
    sh tools/mame/getrom.sh

The script retrieves enhanced Apple IIe system, keyboard and character
ROMs, TimeMaster, Disk II, TransWarp, Votrax and AppleMouse firmware from
the Asimov mirror and Internet Archive. It preserves existing files and
selects the D4/D7-swapped Disk II P5 dump. If a mirror fails, check the
reported file and run the script again.

Supply the BOOTi firmware separately as "$ROMDIR/a2booti.zip".
On each launch, `mame-run.sh` creates a sparse 8 MiB BOOTi disk in
`.running/START.PO`. It copies the 512-byte MAME loader from
`tools/logo/bin/mame.bin` and takes the kernel sector count and logo
table from the first block of `work.po`. No assembler is needed.
The launcher removes the temporary disk on exit and keeps `work.po`.
After a crash, check that MAME has stopped before removing a stale
`.running` directory.

Verify the ROM set before starting the emulator.

    for rom in apple2ee a2booti a2twarp a2tmstho votrsc01a; do
        mame -rompath "$ROMDIR" -verifyroms "$rom" || break
    done

### Starting the emulator

Extract the archive into a fresh directory. On first use the launcher
copies the supplied disk to work.po. Set MAME to the executable and ROMDIR to the directory containing the ROMs.
The launcher uses the apple2ee machine. BOOTi reads the temporary START.PO and the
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

### TransWarp interrupts

With the accelerator in slot 2, the Lua bridge forwards the motherboard
IRQ level to the accelerator on the supported MAME build. The processor
handles masking and interrupt entry. Check for "BSD65 Lua - TransWarp IRQ
bridge" on the host and "VIA T1 IRQ: verified" at guest boot. Keep the
Mockingboard enabled for the default timer. RTC polling alone does not
provide alarms.

## MII_EMU

[Michel Pollet's MII emulator](https://github.com/buserror/mii_emu)
supports 265BSD. Attach a writable copy of the supplied .po image as
the first SmartPort disk and cold boot the enhanced Apple IIe.

With expanded memory, check the RAM filesystem with df /tmp. Launch
applesoft and enter the following commands at the BASIC prompt.

    PREFIX /usr/local/applesoft
    CAT
    CATALOG

Both listings should show the same directory. To test each command on
first use, cold boot again and reverse the order. See [Applesoft](APPLESOFT.md).
