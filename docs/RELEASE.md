# System overview

2.65BSD runs on an enhanced Apple //e with a 65C02 and at least 128 KiB.
The system boots from a V7 disk and starts a Bourne shell after login.
Keep a backup of the supplied disk. Change the initial root and demo
passwords on a private working copy.

## Starting the system

Run `./mame-run.sh` from the extracted tree. MAME uses BOOTi and the Lua
disk bridge in `tools/mame/`. A blank line separates boot messages from
the login prompt. The underscore follows edits to the account name.
Passwords have no echo. After login the console displays `/etc/motd`.

The launcher reuses work.po. To test a different disk, close the emulator
and move the old working copy to a safe location first.

## Storage and networking

With enough RAMWorks memory the system mounts a volatile V7 filesystem
on /tmp. Check `df /tmp` before copying data. Store permanent files on
the root disk or a writable secondary volume.

The W5100 supports DHCP. The Uthernet CS8900A and LANceGS use static
IPv4 addresses on the local subnet. A disabled startup setting leaves
the interface untouched. Use `cards` and `ifconfig` to inspect the hardware.

## Rebuilding

Run `./rebuild.sh` with Python, cc65, a POSIX shell and sha256sum available.
The build uses a private directory for intermediate disks, checks the V7
filesystem and verifies that rebuilt.po matches the supplied disk byte for
byte. Use `sha256sum -c SHA256SUMS` to verify a freshly extracted archive.

## Guides

- [Emulators](EMULATORS.md), [console](manual.md) and [accounts](TECH.md#console-login)
- [Kernel](KERNEL.md), [storage](TECH.md#storage) and [networking](NET.md)
- [Editors](editor.md), [C](LANGUAGES.md#kr-c-and-pcc), [Pascal](LANGUAGES.md#pascal-x80) and [Fortran](LANGUAGES.md#native-fortran)
- [Technical reference](TECH.md)
