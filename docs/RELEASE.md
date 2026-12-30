# 2.65BSD — Programs added between 0.25 and 0.27.43

The 0.27.43 disk adds 45 executable names in `/bin` and three in `/usr/local/bin` compared with 0.25. The tables group aliases and separate interactive commands from internal tools.

## Languages and development tools

| Command | Purpose |
| --- | --- |
| `applesoft`, `basic` | Start the Apple II ROM BASIC interpreter or run a BASIC program with access to files through the operating system. |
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
| `wget` | Download files over HTTP or FTP. Use `-O` to select the destination, including `/dev/null`. |
| `rsync` | List or retrieve files from an anonymous rsync daemon over the W5100 interface. |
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
| `csnfsmnt`, `cssmbmnt`, `csindex` | Mount NFS and SMB shares and index their contents on that stack. |
