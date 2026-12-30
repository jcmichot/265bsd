# 265BSD

265BSD is a Unix-like operating system for the **Apple //e Enhanced**. Its name pays tribute to **2.11BSD**, which the project's author once ran on a PDP-11. The boot banner reads `2.65BSD`, a nod to the 6502 family.

The system boots from a Unix V7 filesystem, runs a shell on an 80-column console, and includes `vi`, Unix utilities and a native K&R C toolchain. The project's own kernel runs on a 65C02 with **128 KiB of RAM**. RAMWorks adds space for process images, disk caching and large builds.

The system also includes native compilers for C89, Pascal and Fortran 77, the Applesoft BASIC interpreter and a RAMWorks-backed `/tmp` filesystem.

[Release notes](docs/RELEASE.md)

[Technical documentation](docs/TECH.md)

## Download image

[**Download 265bsd-02743.po**](https://raw.githubusercontent.com/jcmichot/265bsd/HEAD/265bsd-02743.po) (32 MiB) — bootable disk image for the Apple //e Enhanced, Apple2js and MAME.

Keep the original image as a backup and boot from a writable copy.

- **Apple //e Enhanced** — use a compatible hard disk controller such as BOOTi and select the image as the boot disk.
- **[Apple2js](https://www.scullinsteel.com/apple//e)** — load the image as the first SmartPort hard disk and reset the emulator.
- **MAME** — place `265bsd-02743.po` next to `mame-run.sh` in the [project directory](https://github.com/jcmichot/265bsd). The script creates `work.po` on first launch. See [EMULATORS.md](docs/EMULATORS.md) for details.

## Processes and scheduling

The kernel provides 4 to 64 process slots, depending on available RAM. At boot it tests periodic IRQ sources and uses the first one that delivers interrupts. A working timer lets the scheduler preempt processes that use the BRK interface.

Without a periodic IRQ, scheduling is cooperative. The kernel polls the real-time clock when available, but a program that never yields or makes a system call can monopolize the CPU. Some commands, including compiler passes, run synchronously.

## Console

Boot always uses the built-in 80-column display. Run `cards` to check the ROM probes and `console` to see the active driver and geometry. Switch back with `console apple80`. The Apple keyboard stays active.

| Command | Display | TERM |
| --- | --- | --- |
| `console apple80` | 80 by 24 | apple80 |
| `console ultraterm` | Videx UltraTerm, 132 by 24, experimental | ultraterm |
| `console serial 100 30` | Super Serial Card, 9600 8N1 | vt100 |
| `console telnet 192.0.2.10 2323` | Outbound W5100 connection to a trusted console peer | vt100 |

**Telnet gives the peer control of the shell without authentication or encryption.** Use only on an isolated network. No listener starts at boot. See `man console` and [TECH.md](docs/TECH.md#console-and-pipes).

Both interactive shells set `COLUMNS`, `LINES` and `TERM`. The editor, system monitor, column listing and pager use the active size. Native C programs can use `ioctl(1, TIOCGWINSZ, &ws)` or the single-screen curses subset. See `man curses`.

## File transfers on the W5100

Use an isolated network with trusted servers. Configure the card with
`dhcp` or `ifconfig`. Use existing local directories as mount points.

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
rsync --list-only 192.0.2.12::pub/
```

The mount indexes names and sizes, then reads contents on demand.
Remount after server changes. SMB requires unsigned guest or anonymous
access. NFSv3 uses UDP and AUTH_SYS. The separate `rsync` client pulls
files over plain TCP from anonymous protocol 29 modules.
See `man mount`, `man smb`, `man nfs` and `man rsync`.

## Storage

The root disk is `/dev/hd1`. Up to 16 secondary volumes can be mounted. The examples below use two V7 hard disks, an existing ProDOS volume and a 140 KiB Disk II floppy in slot 6, drive 2.

### Create a V7 volume

For blank physical media, use a writable block device supported by the driver. Skip the host commands and check the device name and capacity in 265BSD. The physical Disk II driver is read-only. The floppy example uses the writable virtual disk bridge.

For emulation, stop the emulator first. On Linux or FreeBSD, run these commands from the repository root. Each image contains 512-byte blocks. The bridge maps each filename to the matching device under `/dev`. Existing files are left untouched.

```sh
test -e hd3.po    || dd if=/dev/zero of=hd3.po    bs=512 count=32768
test -e hd4.po    || dd if=/dev/zero of=hd4.po    bs=512 count=16384
test -e fds6d2.po || dd if=/dev/zero of=fds6d2.po bs=512 count=280
```

Boot 265BSD and run `newfs` without options to preview each layout. Expect 16 MiB, 8 MiB and 140 KiB respectively. Check the mounts and confirm that each target is blank and unmounted.

```sh
mount
newfs /dev/hd3
newfs /dev/hd4
newfs /dev/fds6d2
```

**`newfs -F` destroys the existing filesystem.** Run only the lines for blank devices verified above. Never format the root disk or the existing ProDOS disk.

```sh
newfs -F /dev/hd3
newfs -F /dev/hd4
newfs -F /dev/fds6d2
```

### Mount the volumes

The supplied root already contains `/home`. Create the other mount points once. The ProDOS example assumes an existing `prodos.po` attached as `/dev/hd2`.

```sh
mkdir /floppy
mkdir /opt
mkdir /prodos
mount -t v7 -o rw /dev/hd3 /home
mount -t v7 -o rw /dev/hd4 /opt
mount -t prodos /dev/hd2 /prodos
mount -t v7 -o rw /dev/fds6d2 /floppy
df -hi
```

To mount the same volumes at boot, add these entries to `/etc/fstab`.

```text
/dev/hd3    /home   v7     rw 0 0
/dev/hd4    /opt    v7     rw 0 0
/dev/hd2    /prodos prodos ro 0 0
/dev/fds6d2 /floppy v7     rw 0 0
```

ProDOS also supports `-o rw` for selected operations, including copying to a new file. Direct editing with `vi` requires a V7 working copy.

## Native C compiler

`/bin/cc` and `/bin/pcc` share an inode. PCC generates 65C02 machine code. All 24 [K&R regression tests](tests/kr-current/) pass on the native compiler. The suite covers selected features of the language.

Save this small K&R program as `twice.c` in a writable directory.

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

```console
# cc -o twice twice.c
OBJECT BYTES 100
# ./twice
42
```

Plain ASCII copies of all four documents are installed in `/usr/local/265BSD` as `README.TXT`, `TECH.TXT`, `EMULATORS.TXT` and `UPDATE.TXT`.

See [TECH.md](docs/TECH.md) for the architecture, hardware support and known compiler limitations.

## Installed commands

The listing shows the public command names. The shell is listed under
its standard alias. Run `ls -FCa /bin` for all names on the disk.

```text
./             cut*           join*          pccframe*      su*
../            date*          kill*          pccg16*        sum*
append*        dd*            killall*       pccpack*       swap*
applesoft*     df*            ld*            pccrec*        sync*
ar*            dhcp*          ld32*          pcctypes*      sysctl*
as*            dirname*       less*          pccw*          systat*
awk*           disk*          let*           pccx*          tac*
basename*      diskcheck*     lex*           ping*          tail*
bash*          diskerr*       listen*        pix*           tar*
basic*         dmesg*         ln*            primes*        tcp*
benchmark*     dns*           login*         printenv*      tee*
bld*           dos33*         look*          printf*        telnet*
c4*            du*            ls*            ps*            telnetd*
cache*         echo*          make*          pwd*           test*
cal*           ed*            man*           pxp*           ticks*
cards*         ee*            mem*           random*        time*
cat*           egrep*         mkdir*         ranlib*        tmpboot*
cc*            env*           mkfifo*        reboot*        tmptest*
cc1*           expr*          mkfile*        renice*        top*
cgen*          f77*           more*          rev*           touch*
checkeq*       factor*        mount*         rm*            tr*
chgrp*         false*         mv*            rmdir*         true*
chmod*         fgrep*         nano*          rsync*         tsort*
chown*         file*          netindex*      save*          tty*
cksum*         find*          netstat*       sed*           udp*
clear*         free*          newfs*         sed.ov         ue*
clocktest*     fsck*          nfs*           selnfs*        umount*
cmp*           ftp*           nfsmount*      selsmb*        uname*
comm*          ftpcli*        nice*          sh*            uniq*
console*       ftpd*          nl*            sha1*          uptime*
cp*            getty*         nm*            sha256*        vi*
cpp*           grep*          nslookup*      size*          vi0*
csdiag*        hd*            od*            sleep*         video*
csget*         head*          osplit*        smb*           vmstat*
csindex*       help*          passwd*        smbmount*      wc*
csnfs*         hostname*      pc*            smbprobe*      wget*
csnfsmnt*      id*            pcc*           sort*          write*
cssmb*         ifconfig*      pcc1*          split*         yacc*
cssmbmnt*      iostat*        pcc16*         strings*       yes*
csudp*         jobs*          pcc2*          strip*
```

## Games and local tools

Run /usr/local/bin/hack to play Hack or /usr/local/bin/mystery to start
Mystery House. Hack requires a 4 MiB RAMWorks card. Start a fighter with
`hack -F`, press `i` for inventory and `S` to save. Run `hack` again to
resume. Press Ctrl-C to leave Mystery House.

```text
$ ls /usr/local/bin
arithmetic  b2e       backgammon  br32     br32ov
chess       fish      fortune     hack     hangman
lantern     mbtest    mpcheck     mystery  quiz
```
