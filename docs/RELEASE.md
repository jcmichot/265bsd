# 2.65BSD — Programs added between 0.25 and 0.27.50

The 0.27.50 disk adds 50 executable names in `/bin` and three in `/usr/local/bin` compared with 0.25. The tables group aliases and separate interactive commands from internal tools.

## Maintenance changes
 
- Mounted SMB and NFS reads reuse file handles across sequential windows.
- TCP receive loops and regular-file reads in dd reduce copying.
- The MAME launcher creates its private BOOTi image at startup.

- Shell completion keeps long NFS and SMB names clear of executable memory.
- Background checksums can read remote files.
- Native fsck supports read-only checks of the root filesystem.
- Remote files over 32 MiB produce an explicit size diagnostic.

## Languages and development tools

| Command | Purpose |
| --- | --- |
| `applesoft`, `basic` | Start the Apple II ROM BASIC interpreter or run a BASIC program with access to files through the operating system. |
| `c89` | Compile C with the ANSI front end. |
| `pc` | Compile Pascal source into a native executable. |
| `pix` | Compile and run a Pascal program in one step, then remove the temporary executable. |
| `pxp` | Run a Pascal program and report how often each instrumented statement executed. |
| `f77` | Compile and link Fortran 77 programs. Examples are in `/usr/local/f77`. |
| `ld32` | Link programs for the 32 KiB BRK32 memory model, with optional overlays. |
| `strings` | Extract printable text from binary files. |

The existing `cc` driver also gained a C89 front end through `cc -ansi`. The new `/lib/c2` and `/lib/c2b` passes optimize generated 65C02 code.

## Editors

| Command | Purpose |
| --- | --- |
| `ee`, `ue` | Start MicroEMACS. Use Ctrl-X S to save and Ctrl-X Q to quit. |
| `nano` | Edit text using the keyboard shortcuts displayed at the bottom of the screen. |
| `vi0` | Run the earlier implementation of `vi` for compatibility. |

## Accounts and permissions

| Command | Purpose |
| --- | --- |
| `getty` | Prepare the console and prompt for a login name. |
| `login` | Authenticate a user and start the account’s shell. |
| `passwd` | Change an account password. |
| `su` | Start a shell under another user identity. |
| `id` | Display user and group identifiers. |
| `chmod` | Change file access permissions. |
| `chown` | Change the owner of a file or directory. |
| `chgrp` | Change the group associated with a file or directory. |

## Network clients

| Command | Purpose |
| --- | --- |
| `arp` | Display link addresses and query an on-link peer. |
| `route` | Manage IPv4 routes and inspect the next hop. |
| `traceroute` | Trace an IPv4 path with increasing ICMP hop limits. |
| `wget` | Download files over HTTP or FTP. Use `-O` to select the destination, including `/dev/null`. |
| `rsync` | List or retrieve files from an anonymous rsync daemon over Uthernet, Uthernet II or LANceGS. |
| `smb` | Browse directories and read files on an SMB share without mounting it. |
| `smbprobe` | Check SMB negotiation, session setup and access to a share. |

The existing `mount` command now exposes read-only NFS and SMB shares as local directories through `-t nfs` and `-t smbxfs`.

## Apple II software and diagnostics

| Command | Purpose |
| --- | --- |
| `mystery` | Launch Mystery House, the graphical adventure, through Applesoft BASIC. |
| `video` | Show which program holds the local display. |
| `br32`, `br32ov` | Test the 32 KiB auxiliary memory arena with and without overlays. |
| `tmptest` | Exercise large writes and reads on a RAM-backed `/tmp`. Run on a test disk with an empty temporary filesystem. |

`mystery`, `br32` and `br32ov` are installed in `/usr/local/bin`. Hack was already present in 0.25.

## Internal tools

These programs are normally invoked by the compiler, startup scripts or other commands.

| Program | Purpose |
| --- | --- |
| `pccframe`, `pccrec`, `pcctypes` | Handle large stack frames, structure and union layouts, and C type declarations. |
| `dos33` | Support access to Apple DOS 3.3 disks through `mount -t dos33`. |
| `tmpboot` | Set up the temporary V7 filesystem when RAMWorks memory is available. |
| `ftpcli` | Provide the interactive client behind the existing `ftp` command. |
| `selnfs`, `selsmb` | Select the appropriate network mount helper for the detected Ethernet card. |
| `nfsmount`, `smbmount`, `netindex` | Mount network shares and build their local directory and inode indexes. |
| `csdiag`, `csudp` | Run network diagnostics and UDP tests on the CS8900A stack. |
| `csget` | Handle HTTP and FTP downloads on that stack. |
| `csnfs`, `cssmb` | Provide NFS and SMB client operations on that stack. |
| `csnfsmnt`, `cssmbmnt`, `csindex` | Mount NFS and SMB shares and look up files on demand. |

## Runtime changes

The MAME bridge routes slot interrupts to the TransWarp processor.
The shell retains its input overlay on empty lines. The echo command
streams wildcard matches from V7 directories. Applesoft preserves the
display during directory operations with a RAM-backed temporary filesystem.

## Updates to existing network commands

- The FTP client supports wildcard transfers with `mget` and `mput`, restart with `reget`, and active transfers with `PORT`.
- The rsync client supports recursive downloads, file verification and skipping unchanged files across all three Ethernet interfaces.
- By default, `ping` sends five requests one second apart. Use `-i` for fractional intervals or `-f` for flood mode. Flood mode and intervals below one second require root.
- The LANceGS driver checks the receive FIFO directly. Flood tests in MAME still show intermittent packet loss.

## Console and network changes

- `xj` is the internal helper for X80 job control. Use Ctrl-Z, `jobs`,
  `fg` and `bg` from the shell. Four jobs can share the console.
- SMBxFS uses 8 KiB read windows and reports the failed command, status
  and byte offset. NFS and SMB listings show modification times.
- `ls -lh` displays readable sizes. `dd status=progress` updates one line.
- Shell completion accepts long remote names. See TECH.md for job
  limits and NET.md for remote filesystem behavior.
