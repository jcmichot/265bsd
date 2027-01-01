<p align="center">
  <img src="tools/logo/2.65BSD-DHGR.png" alt="2.65BSD boot logo" width="420">
</p>

# 265BSD

265BSD is a Unix-like operating system for the **Apple //e Enhanced**. Its name pays tribute to **2.11BSD**, which the project's author once ran on a PDP-11. The boot banner reads `2.65BSD`, a nod to the 6502 family.

The system boots from a Unix V7 filesystem, runs a shell on an 80-column console, and includes `vi`, Unix utilities and a native K&R C toolchain. The project's own kernel runs on a 65C02 with **128 KiB of RAM**. RAMWorks adds space for process images, disk caching and large builds.

The system also includes native compilers for C89, Pascal and Fortran 77, the Applesoft BASIC interpreter and a RAMWorks-backed `/tmp` filesystem.

[Release notes](docs/RELEASE.md)

[Technical documentation](docs/TECH.md)

## Disk image

[**265bsd-02750.po**](265bsd-02750.po) (32 MiB) — bootable disk image for the Apple //e Enhanced, Apple2js and MAME.

**Default accounts** Use `root` for administration or `demo` for a regular session. For both accounts, the default password is the same as the login name. Change the default passwords with passwd before connecting to an untrusted network.

Keep the original image as a backup and boot from a writable copy.

- **Apple //e Enhanced** — use a compatible hard disk controller such as BOOTi and select the image as the boot disk.
- **[Apple2js](https://www.scullinsteel.com/apple//e)** — load the image as the first SmartPort hard disk and reset the emulator.
- **MAME** — place `265bsd-02750.po` next to `mame-run.sh` in the [project directory](https://github.com/jcmichot/265bsd). The script creates `work.po` on first launch. See [EMULATORS.md](docs/EMULATORS.md) for details.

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

## Network configuration and file transfers

Use an isolated network with trusted servers. The detected interface (ue0, cs0 or lg0) requests DHCP at boot by default. Automatic renewal needs a periodic IRQ and an empty local login or shell prompt. See [Networking](docs/NET.md) for per-card overrides, `route`, `arp`, `ping`, `traceroute` and `netstat`. Use existing local directories as mount points.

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

Mounting opens the share. Names, metadata and data are read on demand.
Use ls -la on one remote directory at a time. SMB requires unsigned guest or anonymous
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

## Apple2js console

[Apple2js](https://www.scullinsteel.com/apple//e) running 265BSD on an emulated
Apple //e Enhanced with 128 KiB of RAM. The startup scan detects the boot
controller in slot 7, Disk II in slot 6 and a ThunderClock in slot 5.

![Apple2js showing hardware detection and the 265BSD login prompt above the virtual keyboard](docs/apple2js.webp)

## A session on 265BSD

The following commands were run on a separate RAMWorks system under MAME.
The extra memory provides the RAM-backed `/tmp` and `/ram` shown by `df`.

After login, `produce` sends 2,048 bytes through a pipe. `consume` checks each
byte and prints `STREAM OK` when it reaches the end of the stream.

```console
login: root
Password:
Welcome to 2.65BSD
Documentation is installed in /usr/local/265BSD.
. Manual pages are available for all commands. Type man command or man -k.
. The K&R C compiler (cc) for the 65C02 is based on PCC.
. Up to 16 secondary volumes can be mounted.
. Run /bin/cards to list detected hardware.
. Project: https://github.com/jcmichot/265bsd
# produce | consume
STREAM OK
# uptime
4:32AM  up 00:00:16  load averages: 0.23, 0.04, 0.01
# ls -la /
total 74
drwxr-xr-x 13 root       368                - .
drwxr-xr-x 13 root       368                - ..
drwxr-xr-x  2 root      3216                - bin
dr-xr-xr-x  2 root        32                - dev
drwxr-xr-x  2 root       176                - etc
drwxr-xr-x  3 root        48                - home
drwxr-xr-x  2 root      2352                - lib
drwxr-xr-x  2 root        32                - lost+found
drwxr-xr-x  2 root        32                - ram
drwx------  2 root        32                - root
drwxrwxrwx  2 root        32                - tmp
-r--r--r--  1 root     26112                - unix
drwxr-xr-x  9 root       144                - usr
drwxr-xr-x  3 root        48                - var
# df -hi
Filesystem       Size     Used    Avail Use% Inodes IUsed IFree  IU% Mount
/dev/hd1      27.9MiB   7.7MiB  20.2MiB  28%   8192  1343  6849  17% /
tmpfs          1.0MiB  33.5KiB   1.0MiB   4%    512     2   510   1% /tmp
AUX /ram: 5/1079 pages
```

## Installed commands

The listing omits one legacy shell alias.

```console
# ls -FCa /bin
./             cssmbmnt*      jobs*          pccframe*      su*
../            csudp*         join*          pccg16*        sum*
append*        cut*           kill*          pccpack*       swap*
applesoft*     date*          killall*       pccrec*        sync*
ar*            dd*            ld*            pcctypes*      sysctl*
arp*           df*            ld32*          pccw*          systat*
as*            dhcp*          less*          pccx*          tac*
awk*           dirname*       let*           ping*          tail*
basename*      disk*          lex*           pix*           tar*
bash*          diskcheck*     listen*        primes*        tcp*
bash-1.14.7*   diskerr*       ln*            printenv*      tee*
basic*         dmesg*         login*         printf*        telnet*
benchmark*     dns*           look*          ps*            telnetd*
bld*           dos33*         ls*            pwd*           test*
c4*            du*            make*          pxp*           ticks*
c89*           echo*          man*           random*        time*
cache*         ed*            mem*           ranlib*        tmpboot*
cal*           ee*            mkdir*         reboot*        tmptest*
cards*         egrep*         mkfifo*        renice*        top*
cat*           env*           mkfile*        rev*           touch*
cc*            expr*          more*          rm*            tr*
cc1*           f77*           mount*         rmdir*         traceroute*
cgen*          factor*        mv*            route*         true*
checkeq*       false*         nano*          rsync*         tsort*
chgrp*         fgrep*         netindex*      save*          tty*
chmod*         file*          netstat*       sed*           udp*
chown*         find*          newfs*         sed.ov         ue*
cksum*         free*          nfs*           selnfs*        umount*
clear*         fsck*          nfsmount*      selsmb*        uname*
clocktest*     ftp*           nice*          sh*            uniq*
cmp*           ftpcli*        nl*            sha1*          uptime*
comm*          ftpd*          nm*            sha256*        vi*
console*       getty*         nslookup*      size*          vi0*
cp*            grep*          od*            sleep*         video*
cpp*           hd*            osplit*        smb*           vmstat*
csdiag*        head*          passwd*        smbmount*      wc*
csget*         help*          pc*            smbprobe*      wget*
csindex*       hostname*      pcc*           sort*          write*
csnfs*         id*            pcc1*          split*         xj*
csnfsmnt*      ifconfig*      pcc16*         strings*       yacc*
cssmb*         iostat*        pcc2*          strip*         yes*
```

## Games and local tools

Run `hack -F` to start a fighter, press `i` for inventory and `S` to save.
Run `hack` again to resume. Hack borrows 28 RAMWorks banks while it runs.
Start Mystery House with `mystery` and press Ctrl-C to leave the game.

```console
# ls /usr/local/bin
arithmetic  br32        fish        hangman     mpcheck
b2e         br32ov      fortune     lantern     mystery
backgammon  chess       hack        mbtest      quiz
```

## Networking with MII

This [MII emulator](https://github.com/buserror/mii_emu) session shows a CS8900A Ethernet card in slot 3. DHCP configures `cs0`. The console shows the interface address, ARP entries, five replies from `www.free.fr` and the routing table.

![MII console showing DHCP, ifconfig, arp, ping and route show on the Apple IIe](docs/mii_network.webp)
