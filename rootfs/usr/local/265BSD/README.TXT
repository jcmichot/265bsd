265BSD

265BSD is a Unix-like operating system for the Apple //e Enhanced. Its name
pays tribute to 2.11BSD, which the project's author once ran on a PDP-11.
The boot banner reads 2.65BSD, a nod to the 6502 family.

The system boots from a Unix V7 filesystem, runs a shell on an 80-column
console, and includes vi, Unix utilities and a native K&R C toolchain. The
project's own kernel runs on a 65C02 with 128 KiB of RAM. RAMWorks adds
space for process images, disk caching and large builds.

Processes and scheduling

The kernel provides 4 to 64 process slots, depending on available RAM. At
boot it tests periodic IRQ sources and uses the first one that delivers
interrupts. A working timer lets the scheduler preempt processes that use
the BRK interface.

Without a periodic IRQ, scheduling is cooperative. The kernel polls the
real-time clock when available, but a program that never yields or makes a
system call can monopolize the CPU. Some commands, including compiler
passes, run synchronously.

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
eight compiler programs rebuilt themselves byte for byte on a system with 64
auxiliary banks. The K&R compatibility suite currently passes 18 of 24
tests.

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

Plain ASCII copies of all three documents are installed in /usr/local/265BSD
as README.TXT, TECH.TXT and EMULATORS.TXT.

See TECH.md for the architecture, hardware support and known compiler
limitations.

A session on 265BSD 0.17.4

In this boot, the TimeMaster in slot 4 supplies the calendar clock. The
Mockingboard in slot 1 supplies the scheduler IRQ. The first command sends
2,048 bytes through a pipe. consume prints STREAM OK after checking every
byte and reaching end of file.

    2.65BSD 0.17.4-alpa APPLE2E 65C02
    Cards: last scan
    Boot controller: found slot 7
    Auxiliary RAM: 64 banks, total 4160 KiB
    Super Serial Card (SSC) tested [1,2,3,4,5,6] not found
    TimeMaster II H.O. tested [1,2,3,4,5,6] found slot 4
    No-Slot Clock: not probed (slot clock active)
    AppleMouse II tested [1,2,3,4,5,6] not found
    VIA 6522 #1 tested [1,2,5] found slot 1
    Mockingboard (2 VIA) tested [1] found slot 1
    VIA T1 IRQ: verified
    Timer: Mockingboard slot 1 IRQ 128 Hz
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
    drwxr-xr-x  2 root      2064                - bin
    dr-xr-xr-x  2 root        32                - dev
    drwxr-xr-x  2 root        80                - etc
    drwxr-xr-x  2 root        32                - home
    drwxr-xr-x  2 root       256                - lib
    drwxr-xr-x  2 root        32                - lost+found
    drwxr-xr-x  2 root        32                - ram
    drwxr-xr-x  2 root        32                - tmp
    -r--r--r--  1 root     26112                - unix
    drwxr-xr-x  7 root       112                - usr
    drwxr-xr-x  3 root        48                - var
    # ls -FCa /bin
    ./          cut*        hd*         netstat*    reboot*     tcp*
    ../         date*       head*       newfs*      renice*     tee*
    append*     dd*         help*       nfs*        rev*        telnet*
    ar*         df*         ifconfig*   nice*       rm*         telnetd*
    as*         dhcp*       iostat*     nl*         rmdir*      test*
    basename*   dirname*    jobs*       nm*         save*       ticks*
    bash*       disk*       kill*       nslookup*   sed*        time*
    benchmark*  diskcheck*  killall*    od*         sh*         top*
    bld*        diskerr*    ld*         osplit*     sha1*       touch*
    c4*         dmesg*      less*       pcc*        sha256*     tr*
    cache*      dns*        let*        pcc1*       size*       udp*
    cards*      du*         listen*     pcc16*      sleep*      umount*
    cat*        echo*       ln*         pcc2*       sort*       uname*
    cc*         ed*         ls*         pccg16*     strip*      uniq*
    cc1*        expr*       make*       pccpack*    sum*        uptime*
    cgen*       file*       man*        pccw*       swap*       vi*
    cksum*      find*       mem*        pccx*       sync*       vmstat*
    clear*      free*       mkdir*      ping*       sysctl*     wc*
    clocktest*  fsck*       mkfile*     printf*     systat*     write*
    cmp*        ftp*        more*       ps*         tac*
    cp*         ftpd*       mount*      pwd*        tail*
    cpp*        grep*       mv*         ranlib*     tar*
    #

Disk usage with four secondary volumes

After mounting the sample disks shown above, df -hi reports both space and
inode usage. ProDOS has no Unix inode table, so its inode columns contain
dashes. The AUX line shows the memory pool shared by /ram and /tmp.

    # df -hi
    Filesystem       Size     Used    Avail Use% Inodes IUsed IFree  IU% Mount
    /dev/hd1      31.1MiB   1.8MiB  29.3MiB   6%   8192   491  7701   6% /
    AUX /ram + /tmp: 0/2047 pages (512 B), /tmp overflow on V7
    /dev/hd3      16.0MiB  65.5KiB  15.9MiB   1%   1016     3  1013   1% /home
    /dev/hd4       8.0MiB  65.5KiB   7.9MiB   1%   1016     3  1013   1% /opt
    /dev/hd2      32.0KiB   8.0KiB  24.0KiB  25%      -     -     -    - /prodos
    /dev/fds6d2  140.0KiB   4.5KiB 135.5KiB   4%     40     3    37   8% /floppy
    #
