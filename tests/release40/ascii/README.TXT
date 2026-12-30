Native Ethernet test: csudp [message], slot 5, 192.0.2.65 to 192.0.2.1 UDP 6502.
Use a separate lab segment. W5100 commands retain their existing settings.

2.65BSD network guide: set ifconfig_ue0="DHCP" in /etc/rc.conf and run
dhcp -r as root. See man ftp and man wget. Plaintext protocols only.

On an isolated W5100 network, use existing directories for these mounts.
    mount -t smbxfs -o ro,guest //192.0.2.10/public /smb
    mount -t nfs -o ro 192.0.2.11:892/export /nfs
    rsync --list-only 192.0.2.12::pub/
SMB and NFS are read-only. Remount after changes on the server.
See man mount, man smb, man nfs, man rsync and /usr/local/265BSD/TECH.TXT.

2.65BSD 0.27.40 - V7 multi-user support. Log in as root/root or demo/demo.
Change default passwords with passwd. Run id to see groups.
Use cd /home/demo as demo. Native programs share memory. Use trusted code.

265BSD 0.27.40

Boot from a fresh copy of 265bsd-02740.po. Escape skips the DHGR logo.
Keep /bootlogo.rle in place. MAME requires the matching boot/START.PO.
The logo uses temporary RAM only. The default login is root / root.

Console login. Log in as root with the initial password root.
Use passwd to change it. Demo account: demo / demo, uid 100, gid 20.
Use id, su and exit to check identity changes. Trusted local programs only.
Leave the Bourne shell with exit to return to the console login prompt.
GNU Bash 2.05b WIP8 requires 4 MiB RAMWorks and 28 free high banks.
Use /bin/bash-2.05b -i and type exit to return. The boot shell is
/bin/sh. The command /bin/bash still starts Bash 1.14.7.
Keep an earlier work.po separately. run.sh reuses any existing copy.
Check the booted release with sysctl kern.osrelease.

265BSD is a Unix-like operating system for the Apple //e Enhanced. Its name
pays tribute to 2.11BSD, which the project's author once ran on a PDP-11.
The boot banner reads 2.65BSD, a nod to the 6502 family.

The system boots from a Unix V7 filesystem, runs a shell on an 80-column
console, and includes vi, Unix utilities and a native K&R C toolchain. The
project's own kernel runs on a 65C02 with 128 KiB of RAM. RAMWorks adds
space for process images, disk caching and large builds.

Release notes

Technical documentation

Download image

Download 265bsd-02740.po (32 MiB) -- bootable disk image for the Apple //e
Enhanced, Apple2js and MAME.

Keep the original image as a backup and boot from a writable copy.

-   Apple //e Enhanced -- use a compatible hard disk controller such as BOOTi
    and select the image as the boot disk.
-   Apple2js -- load the image as the first SmartPort hard disk and reset the
    emulator.
-   MAME -- place 265bsd-02740.po next to run.sh in the project directory. The
    script creates work.po on first launch. See EMULATORS.md for details.

Processes and scheduling

The kernel provides 4 to 64 process slots, depending on available RAM. At
boot it tests periodic IRQ sources and uses the first one that delivers
interrupts. A working timer lets the scheduler preempt processes that use
the BRK interface.

Without a periodic IRQ, scheduling is cooperative. The kernel polls the
real-time clock when available, but a program that never yields or makes a
system call can monopolize the CPU. Some commands, including compiler
passes, run synchronously.

Console

Boot always uses the built-in 80-column display. Run cards to check the ROM
probes and console to see the active driver and geometry. Switch back with
console apple80. The Apple keyboard stays active.

  Command                          Display                                               TERM
  -------------------------------- ----------------------------------------------------- -----------
  console apple80                  80 by 24                                              apple80
  console ultraterm                Videx UltraTerm, 132 by 24, experimental              ultraterm
  console serial 100 30            Super Serial Card, 9600 8N1                           vt100
  console telnet 192.0.2.10 2323   Outbound W5100 connection to a trusted console peer   vt100

Telnet gives the peer control of the shell without authentication or
encryption. Use only on an isolated network. No listener starts at boot. See
man console and TECH.md.

Both interactive shells set COLUMNS, LINES and TERM. The editor, system
monitor, column listing and pager use the active size. Native C programs can
use ioctl(1, TIOCGWINSZ, &ws) or the single-screen curses subset. See
man curses.

Storage

The root disk is /dev/hd1. Up to 16 secondary volumes can be mounted. The
examples below use two V7 hard disks, an existing ProDOS volume and a 140
KiB Disk II floppy in slot 6, drive 2.

Create a V7 volume

For blank physical media, use a writable block device supported by the
driver. Skip the host commands and check the device name and capacity in
265BSD. The physical Disk II driver is read-only. The floppy example uses
the writable virtual disk bridge.

For emulation, stop the emulator first. On Linux or FreeBSD, run these
commands from the repository root. Each image contains 512-byte blocks. The
bridge maps each filename to the matching device under /dev. Existing files
are left untouched.

    test -e hd3.po    || dd if=/dev/zero of=hd3.po    bs=512 count=32768
    test -e hd4.po    || dd if=/dev/zero of=hd4.po    bs=512 count=16384
    test -e fds6d2.po || dd if=/dev/zero of=fds6d2.po bs=512 count=280

Boot 265BSD and run newfs without options to preview each layout. Expect 16
MiB, 8 MiB and 140 KiB respectively. Check the mounts and confirm that each
target is blank and unmounted.

    mount
    newfs /dev/hd3
    newfs /dev/hd4
    newfs /dev/fds6d2

newfs -F destroys the existing filesystem. Run only the lines for blank
devices verified above. Never format the root disk or the existing ProDOS
disk.

    newfs -F /dev/hd3
    newfs -F /dev/hd4
    newfs -F /dev/fds6d2

Mount the volumes

The supplied root already contains /home. Create the other mount points
once. The ProDOS example assumes an existing prodos.po attached as /dev/hd2.

    mkdir /floppy
    mkdir /opt
    mkdir /prodos
    mount -t v7 -o rw /dev/hd3 /home
    mount -t v7 -o rw /dev/hd4 /opt
    mount -t prodos /dev/hd2 /prodos
    mount -t v7 -o rw /dev/fds6d2 /floppy
    df -hi

To mount the same volumes at boot, add these entries to /etc/fstab.

    /dev/hd3    /home   v7     rw 0 0
    /dev/hd4    /opt    v7     rw 0 0
    /dev/hd2    /prodos prodos ro 0 0
    /dev/fds6d2 /floppy v7     rw 0 0

ProDOS also supports -o rw for selected operations, including copying to a
new file. Direct editing with vi requires a V7 working copy.

Native C compiler

/bin/cc and /bin/pcc share an inode. PCC generates 65C02 machine code. All
24 K&R regression tests pass on the native compiler. The suite covers
selected features of the language.

Save this small K&R program as twice.c in a writable directory.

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

    # cc -o twice twice.c
    OBJECT BYTES 100
    # ./twice
    42

Plain ASCII copies of all four documents are installed in /usr/local/265BSD
as README.TXT, TECH.TXT, EMULATORS.TXT and UPDATE.TXT.

See TECH.md for the architecture, hardware support and known compiler
limitations.

Apple2js console -- 0.25-alpha

[265BSD running in Apple2js with a ProDOS floppy mounted on /prodos]

265BSD 0.25-alpha running in Apple2js on an emulated Apple //e Enhanced with
128 KiB of RAM. The 80-column display shows the output of the pipeline on
the first line.

Reproduce the session on 0.25-alpha

In Apple2js, insert a ProDOS floppy in Disk II drive 2. With the controller
in slot 6, the drive appears as /dev/fds6d2. Create /prodos once and make
sure it is free before mounting the floppy.

    mkdir /prodos
    clear
    produce | consume
    ls /dev
    mount -t prodos /dev/fds6d2 /prodos
    df -hi
    dmesg | head
    uptime

STREAM OK confirms that the pipe transferred all 2,048 bytes. The floppy
mounts read-only. Look for /dev/fds6d2 on /prodos in the output of df -hi.
The V7 floppy in the storage example above uses the same drive with
different media.

A session on 265BSD 0.25

In this boot, the TimeMaster in slot 4 supplies the calendar clock. The
Mockingboard in slot 1 supplies the scheduler IRQ. The first command sends
2,048 bytes through a pipe. consume prints STREAM OK after checking every
byte and reaching end of file.

    2.65BSD 0.25 APPLE2E 65C02
    Cards: last scan
    Boot controller: found slot 7
    Auxiliary RAM: 64 banks, total 4160 KiB
    Videx UltraTerm tested [1,2,3,4,5,6] not found
    Super Serial Card (SSC) tested [1,2,3,4,5,6] not found
    TimeMaster II H.O. tested [1,2,3,4,5,6] found slot 4
    No-Slot Clock: not probed (slot clock active)
    AppleMouse II tested [1,2,3,4,5,6] not found
    VIA 6522 at +00 tested [1,2,5] found slot 1
    Mockingboard/Phasor tested [1] found slot 1
    VIA T1 IRQ: verified
    Timer: Mockingboard/Phasor slot 1 IRQ 128 Hz
    Quantum 62.5 ms
    Disk II tested [1,2,3,4,5,6] found slot 6
    Uthernet II W5100 tested [2,3,5] not found
    Uthernet CS8900A tested [2,3,5] not found
    Welcome to 2.65BSD
    Documentation is installed in /usr/local/265BSD.
    . The K&R C compiler (cc) for the 65C02 is based on PCC.
    . Up to 16 secondary volumes can be mounted.
    . Run /bin/cards to list detected hardware.
    . Project: https://github.com/jcmichot/265bsd
    # produce | consume
    STREAM OK
    # uptime
    12:00AM  up 00:00:15  load averages: 0.26, 0.05, 0.01
    # ls -la /
    total 67
    drwxr-xr-x 12 root       208                - .
    drwxr-xr-x 12 root       208                - ..
    drwxr-xr-x  2 root      2080                - bin
    dr-xr-xr-x  2 root        32                - dev
    drwxr-xr-x  2 root        96                - etc
    drwxr-xr-x  2 root        32                - home
    drwxr-xr-x  2 root       256                - lib
    drwxr-xr-x  2 root        32                - lost+found
    drwxr-xr-x  2 root        32                - ram
    drwxr-xr-x  2 root        32                - root
    drwxr-xr-x  2 root        32                - tmp
    -r--r--r--  1 root     26112                - unix
    drwxr-xr-x  7 root       112                - usr
    drwxr-xr-x  3 root        48                - var
    # ls -FCa /bin
    ./            date*         jobs*         pcc1*         swap*
    ../           dd*           join*         pcc16*        sync*
    ../           dhcp*         kill*         pcc2*         sysctl*
    append*       dirname*      killall*      pccg16*       systat*
    ar*           disk*         ld*           pccpack*      tac*
    as*           diskcheck*    less*         pccw*         tail*
    awk*          diskerr*      let*          pccx*         tar*
    basename*     dmesg*        lex*          ping*         tcp*
    bash*         dns*          listen*       primes*       tee*
    bash-1.14.7*  du*           ln*           printenv*     telnet*
    bash-2.05b*   echo*         look*         printf*       telnetd*
    benchmark*    ed*           ls*           ps*           test*
    bld*          egrep*        make*         pwd*          ticks*
    c4*           env*          man*          random*       time*
    cache*        expr*         mem*          ranlib*       top*
    cal*          factor*       mkdir*        reboot*       touch*
    cards*        false*        mkfifo*       renice*       tr*
    cat*          fgrep*        mkfile*       rev*          true*
    cc*           file*         more*         rm*           tsort*
    cc1*          find*         mount*        rmdir*        tty*
    cgen*         free*         mv*           save*         udp*
    checkeq*      fsck*         netstat*      sed*          umount*
    cksum*        ftp*          newfs*        sh*           uname*
    clear*        ftpd*         nfs*          sha1*         uniq*
    clocktest*    grep*         nice*         sha256*       uptime*
    cmp*          hd*           nl*           size*         vi*
    comm*         head*         nm*           sleep*        vmstat*
    console*      help*         nslookup*     sort*         wc*
    cp*           hostname*     od*           split*        write*
    cpp*          ifconfig*     osplit*       strip*        yacc*
    cut*          iostat*       pcc*          sum*          yes*
    #

Disk usage with four secondary volumes

After mounting the sample disks shown above, df -hi reports both space and
inode usage. ProDOS has no Unix inode table, so its inode columns contain
dashes. The final AUX line shows the memory pool shared by /ram and /tmp.
Use df / /home to select just those filesystems. Files and relative paths
work too. Each volume appears once.

    # df -hi
    Filesystem       Size     Used    Avail Use% Inodes IUsed IFree  IU% Mount
    /dev/hd1      30.1MiB   1.8MiB  28.3MiB   7%   8192   505  7687   7% /
    /dev/hd3      16.0MiB  65.5KiB  15.9MiB   1%   1016     3  1013   1% /home
    /dev/hd4       8.0MiB  65.5KiB   7.9MiB   1%   1016     3  1013   1% /opt
    /dev/hd2      32.0KiB   8.0KiB  24.0KiB  25%      -     -     -    - /prodos
    /dev/fds6d2  140.0KiB   4.5KiB 135.5KiB   4%     40     3    37   8% /floppy
    AUX /ram + /tmp: 0/2039 pages (512 B), /tmp overflow on V7
    #
