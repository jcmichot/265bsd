# Networking

Run `cards` first. The Ethernet probe prefers the W5100. Use a private test
segment and trusted peers. The FTP and HTTP examples send data in clear text.

## Uthernet and LANceGS

The software stack uses a static address and a local /24. Assign a unique
address on the same subnet as the host. For a host at 192.168.65.1 use

```sh
ifconfig 192.168.65.2
ping 192.168.65.1
udp 192.168.65.1 7007 hello
tcp 192.168.65.1 7007 hello
```

The last two commands require an echo service on the chosen port.
A successful ping prints `ICMP echo reply`. Verify that the echoed text
appears on its own line. A send confirmation alone does not prove reception.
If ARP times out, check the selected interface, subnet and host link.
Use numeric addresses for the software stack.

## FreeBSD and MAME

Use the host patch under `tools/mame/freebsd/` when MAME needs an explicit
/dev/tap65 binding. Run `sh tools/mame/freebsd/tap65.sh USER` as root,
replacing USER with the unprivileged emulator account. The helper creates
tap65 and assigns 192.168.65.1/24. It refuses to modify an existing device.
Select TUN/TAP in MAME and check the link with `ifconfig tap65`. Observe
ARP and IP traffic with `tcpdump -ni tap65`. No physical bridge is needed.

## Uthernet II

The startup script runs `dhcp -r`. This reads /etc/rc.conf. The last
assignment wins. A missing setting or `ifconfig_ue0="NO"` leaves the
interface unchanged. To request a lease at boot use

```sh
ifconfig_ue0="DHCP"
```

For a static W5100 address use

```sh
ifconfig_ue0="inet 192.168.65.2 netmask 255.255.255.0"
defaultrouter="192.168.65.1"
nameserver="192.168.65.1"
```

Set the router and resolver to services on the actual subnet. Run
`dhcp -r` as root to apply changes. A direct `dhcp` request ignores the
startup setting. There is no background renewal daemon. The W5100 policy
does not assign addresses to CS8900A or LANceGS cards.

## Transfers

```sh
ftp 192.168.65.1 get sample /tmp/sample
wget -O /dev/null http://192.168.65.1/sample
wget -O /tmp/web http://192.168.65.1/sample
```

Use separate destination names. Compare the downloaded bytes with the
source before timing transfers. A null destination measures the receive
path without filesystem writes. Check `df /tmp` before using the RAM disk.

#### SMB2 and NFSv3 mounts

Configure the W5100 and use a writable V7 boot disk. The two examples
below use different servers on a trusted network. Create the local
directories once, then mount from outside those directories.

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
```

The mount helper scans the remote directory tree breadth first.
`netindex` builds V7 directories, inodes and block maps and then publishes
the root in the secondary mount table. Types 5 and 6 select SMB and NFS.
Ordinary lookup, stat, open, seek and read use the same local metadata.
The kernel rejects writes to both types. `df` prints dashes for unknown
server capacity. Neither type is replayed by `mount -a`. Leave the mounted
tree before calling `umount` with its local path.

The disk space reserved for each secondary slot holds 336 sectors.

|Sector range|Contents|
|---|---|
|0-15, 16-31|V7 inodes and relative paths|
|32-138|Directory records and indirect block tables|
|139|Mount parameters and file map|
|140-171, 172-203|Protocol reader and saved foreground program|
|208-335|One 64 KiB data window|

A read outside the current window saves the caller's X80 area, loads
the reader and opens a session on W5100 socket 0. The reader fetches
up to 64 KiB from the aligned file offset and writes the data to disk.
The kernel restores the caller before returning. A second window or
another file replaces the cached data for that mount. Avoid concurrent
network activity and changes on the server. Unmount and remount to
refresh names, sizes and cached bytes. Unmounting leaves residual data
and saved program pages on the working disk.

A mount can hold 117 entries below its root. Each name may contain up
to 14 printable ASCII bytes. Avoid spaces. Backslashes, colons, asterisks
and question marks are rejected. The relative path limit is 57 bytes.
The absolute local mount point may use 45 bytes. NFS symbolic links
and SMB reparse points are skipped. A file can use up to 6 MiB, subject
to the shared limits of 120 virtual 128 KiB ranges and 107 directory
and indirection sectors. Exceeding a limit aborts the mount.

SMB negotiates the dialect over TCP port 445. It uses anonymous
NTLMSSP without SPNEGO or passwords and accepts guest or null sessions.
Servers requiring signing or encryption are incompatible. NFS uses
MOUNT v3 on the specified UDP port and NFSv3 on UDP 2049, with source
port 900 and AUTH_SYS UID and GID 65534. The mount forms
`192.0.2.11:892/export` and `192.0.2.11:892:/export` both select
mountd port 892. The short form `192.0.2.11:/export` uses port 20048.
Failed UDP requests are not retried. Use both protocols only for public files on a trusted network.

### Network commands

On the W5100, run `dhcp` to request a lease or `dhcp -r` to use the startup settings.
Use `ftp` for interactive transfers. For a single download to a new V7
file, `smb get` and `nfs get` bypass the mount index and disk window.

```sh
smbprobe 192.0.2.10 public
smb ls 192.0.2.10 public
smb get 192.0.2.10 public note /copy1
nfs 192.0.2.11 892 /export
ls /net
nfs get /net/note /copy2
nfs umount
```

The legacy `/net` route serves `ls`, `cat` and `nfs get` only. Use
`mount -t nfs` with a local directory for normal program access.
The NFS reader requests up to 1,024 bytes at a time. It reuses the XDR
request template, updates the offset and count, and passes the validated
payload to the consumer directly from the receive buffer.

#### Pulling a directory with rsync

The cc65 X80 client uses protocol 29 and an anonymous rsync module on
plain TCP. Use an IPv4 address and a trusted network. The double colon
selects port 873. For a different port, use `192.0.2.1:8873:pub/`.

```sh
rsync --list-only 192.0.2.1::pub/
rsync -vv --whole-file 192.0.2.1::pub/file /file
rsync -v --verify-disk -rtp 192.0.2.1::pub/ /mirror
```

Recursive mode needs write access to `/.rs65-list`. Use a dedicated V7
directory and names of up to 14 bytes. The client skips files whose
size and mtime match, so a change that preserves both can be missed.
It transfers changed files in full, preserves rwx bits and mtime, and
leaves extra local files in place. The receiver checks the MD4 digest.
`--verify-disk` also rereads the staged file on V7 before installation.
`-vv` or `--progress` reports progress every 16 KiB.
