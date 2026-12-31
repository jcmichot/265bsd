# Networking

Run `cards` first. The Ethernet probe prefers the W5100. Use a private test
segment and trusted peers. The FTP and HTTP examples send data in clear text.

## Interface configuration

At boot, `/etc/rc` runs `dhcp -r`. The supplied `/etc/rc.conf` sets
`ifconfig_default="DHCP"` for whichever card is detected. With no
Ethernet card, `dhcp -r` exits silently.

For a fixed address across card changes, replace the common setting
and set the router and resolver in `/etc/rc.conf`. For example, on an
isolated network with a host at 192.168.65.1 use

```sh
ifconfig_default="inet 192.168.65.2 netmask 255.255.255.0"
defaultrouter="192.168.65.1"
nameserver="192.168.65.1"
```

Choose an unused address. Use the actual router and DNS server on your
network. All three interfaces support a subnet mask and default gateway.
For local traffic ARP resolves the destination. For remote traffic ARP
resolves the gateway while the IP packet retains the destination address.

| Interface | Card | Optional override |
| --- | --- | --- |
| ue0 | Uthernet II (W5100) | `ifconfig_ue0` |
| cs0 | Uthernet (CS8900A) | `ifconfig_cs0` |
| lg0 | LANceGS | `ifconfig_lg0` |

An interface override takes priority over `ifconfig_default` regardless
of line order. The last assignment to the same key wins. An empty value
or `NO` leaves the current address and any renewal timer untouched.
Remove the override to inherit the common setting. A static assignment
cancels renewal. A bare address defaults to /24. Use a prefix from /1
through /32 or a contiguous netmask. Set `defaultrouter` for static
IPv4 only.

As root, run `dhcp -r` to reload the file or `dhcp` to request a lease
without reading it. All three interfaces request the subnet mask, router
and DNS server (options 1, 3 and 6). An explicit IPv4 `nameserver` in
the file overrides DHCP DNS through renewal when using `dhcp -r`.
An empty value or `NO` allows DHCP DNS.

### Lease renewal

A finite lease arms a cooperative renewal timer.
The client uses DHCP options 51, 58 and 59 for the lifetime, renewal
time (T1) and rebinding time (T2). Without explicit timers it uses half
and seven eighths of the lifetime. At T1 the client sends DHCPREQUEST
directly to the server. At T2 it broadcasts the request. When the client
detects expiry, it drops the address and restarts discovery. A negative
acknowledgement also invalidates the address, with discovery scheduled
for a later service pass.

Automatic service requires periodic interrupts and an empty local login
or shell prompt. A running application, a partially typed command, serial
input or a password prompt can defer it beyond expiry. The next service
pass checks elapsed time before sending. Allow a long enough lease for
foreground work. The client stores timing data in /etc/dhlease. The
record alone cannot enable DHCP after reboot. Infinite leases have no
timer.

Use `dns` to display the resolver, `dns 192.168.65.1` to change it as
root and `nslookup host.example` to request an IPv4 address. The software
resolver uses UDP and the first nameserver in /etc/resolv.conf. It does
not retry truncated responses over TCP. Use numeric addresses for mounts.

### Manual configuration

The following example replaces any lease and clears the gateway.
Use it for a local test. Run `dhcp -r` to reapply the boot settings.

```sh
ifconfig 192.168.65.2/24
ifconfig
ping 192.168.65.1
udp 192.168.65.1 7007 hello
tcp 192.168.65.1 7007 hello
```

The last two commands require an echo service on the chosen port.
Verify that the echoed text appears on its own line.

## Routes and diagnostics

The same commands work on ue0, cs0 and lg0. Use addresses from the
local test network. The examples below assume a router at 192.168.65.1.

```sh
route
route add default 192.168.65.1
route add 198.51.100.0/24 192.168.65.3
route get 198.51.100.10
arp -a
arp 192.168.65.1
ping -c 5 host.example
traceroute -m 15 host.example
netstat -an
netstat -l
netstat -rn
route delete 198.51.100.0/24
```

Root can replace the active default route. A later DHCP lease or static
interface assignment can replace it again. The software routing table
stores eight network or host routes in /etc/routes. A bare destination
means a single host. The longest matching entry with an on-link gateway
wins. Use `route show` to spot inactive entries after a subnet change.
The ICMP tools use this table on all cards. The W5100 hardware
transport and compact mounted-file readers use the interface default
gateway. ARP queries are active. With -a the tool shows the local MAC
and requests the gateway MAC.

By default `ping host` sends five requests with 56 data bytes at one-second
intervals. Use `ping -c 3 -i 1.5 host` to change the count and interval.
Only root may use intervals below one second or `-f`. Flood mode sends on
a reply or after a nominal 10 ms, whichever comes first. The CPU, card
and periodic clock limit the actual rate. Do not combine `-f` and `-i`.
Use a private network for rapid tests. The local periodic
interrupt counter measures elapsed time. With a 128 Hz timer a tick
lasts 7.8125 ms. A less-than sign marks a same-tick reply. Summary
statistics include zero ticks for such samples. Traceroute increases
the TTL of each ICMP echo request and checks the quoted probe in each
ICMP error. A star means no matching reply. These commands require
socket zero to be free for W5100 MACRAW access.

Netstat shows bound UDP ports and TCP states. UDP has no listen state.
On cs0 and lg0 a foreground command owns its sockets. Press Ctrl-T during
listen, telnet, telnetd, ftpd or a TCP/UDP diagnostic to see live endpoints.
The sockets close before the shell regains control. An installed server
is not an open port. No service starts listening automatically.

## FreeBSD and MAME

Use the host patch under `tools/mame/freebsd/` when MAME needs an explicit
/dev/tap65 binding. Run `sh tools/mame/freebsd/tap65.sh USER` as root,
replacing USER with the unprivileged emulator account. The helper creates
tap65 and assigns 192.168.65.1/24. It refuses to modify an existing device.
Select TUN/TAP in MAME and check the link with `ifconfig tap65`. Observe
ARP and IP traffic with `tcpdump -ni tap65`. The helper does not provide DHCP, DNS or routing. Supply these services
on the test segment. Check a local peer and a host beyond the gateway
with ping. Capture Ethernet addresses with `tcpdump -eni tap65` to confirm
which MAC address receives each packet.

## Transfers

```sh
ftp 192.168.65.1 get sample /tmp/sample
wget -O /dev/null http://192.168.65.1/sample
wget -O /tmp/web http://192.168.65.1/sample
```

Use separate destination names. Compare the downloaded bytes with the
source before timing transfers. A null destination measures the receive
path without filesystem writes. Check `df /tmp` before using the RAM disk.

#### Capacity and throughput

    df -hi
    df -h /smb
    df -i /nfs
    dd if=/smb/fichier of=/dev/null bs=1m status=progress
    dd if=/nfs/fichier of=/dev/null bs=1m status=progress

Each df invocation queries the mounted root on demand. NFSv3 FSSTAT
reports byte and file counts. SMB2 QUERY_INFO requests
FileFsFullSizeInformation and falls back to FileFsSizeInformation
when the server rejects the full query. Both paths use 64-bit counters.
Plain df reserves 18 columns per 512-byte block count so that even a
17-digit count has a leading separator. Use df -h for compact output.
Used excludes all free space. Avail is the space available to the caller,
which may be smaller under a quota. Use% rounds up Used / (Used + Avail).
The SMB fallback provides only one free count. A dash means that a counter
is unavailable. SMB does not report inode counts through these queries.

For plain copies, bs=1m means a 1 MiB logical record. The largest working
chunk is 2 KiB. Count, skip and seek refer to logical records. Conversions
still require a block size of at most 2 KiB. With status=progress, dd updates
one console line between completed chunks, at most once per second.
It reports exact bytes, rounded decimal and binary sizes, elapsed time
and average kB/s. A blocking network read can delay the next update.
The final record counts are followed by elapsed seconds and bytes/sec.
Fractional seconds reflect the resolution of the system clock.
The timer starts after opening the files. A transfer shorter than one
timer tick cannot yield a rate.

#### Measuring sustained reads

Use the same file on both mounts. Choose several complete 64 KiB windows
and leave enough space in the RAM-backed part of `/tmp`. A 256 KiB file
works well. Remount between trials to avoid a warm window. Start with
unused destination names.

```sh
dd if=/smb/sample of=/dev/null bs=1m status=progress
dd if=/nfs/sample of=/dev/null bs=1m status=progress
dd if=/smb/sample of=/tmp/smb.out bs=1m status=progress
dd if=/nfs/sample of=/tmp/nfs.out bs=1m status=progress
cksum /tmp/smb.out
cksum /tmp/nfs.out
```

Compare the final byte counts and checksums with the original on the
server. A successful mount only confirms that the share is accessible.

With equal input and output record sizes and no conversion, `dd` can
discard complete, aligned network windows destined for `/dev/null`.
The reader receives and validates the entire response, stages the first
sector for the filesystem and invalidates the discarded window. A short
tail follows the normal read path. This test measures receive throughput.

A copy to `/tmp` also pays for staging, V7 allocation and writes. Regular
file reads in `dd` request up to 2 KiB in one filesystem call, bounded by
the record and EOF. Physical disks and pipes retain sector-sized reads.
Check free space before interpreting a result as RAM throughput. A copy
that spills onto the root disk measures a different workload.

On the LANceGS, repeated requests can make stored copies substantially
slower even when the file is correct. Compare several runs. A repeated
SMB READ at an earlier offset can indicate a window restart. Results
from a simulated peer may differ from a NAS on a physical LAN.

#### SMB2 and NFSv3 mounts

Configure the Ethernet interface and use a writable V7 boot disk. The two examples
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

Mounting connects to the share or export and publishes just its root.
No directory enumeration runs at mount time. An explicit pathname
triggers an NFS LOOKUP or an SMB CREATE with FILE_OPEN for each component.
The client reads metadata for that object and maps logical sectors directly.
Both mounts are read-only. Leave the tree before running umount.

Use one remote directory per ls invocation. READDIR and QUERY_DIRECTORY
deliver names in server order. Use ls -la for dot files, file types,
read-only permissions and byte counts. A dash marks an unavailable owner
or modification time. Permissions and link counts describe the mounted
view. The listing does not retrieve the server ACL.

    ls -la /nfs
    ls -la /smb
    find /nfs -print
    du -a /smb
    echo /nfs/*

The directory reader for find, du and wildcard expansion fills a window
only when a caller reads that directory. It splits a name across 16-byte
records when necessary. Inode values 65535, 65534 and 65533 identify a
continuation, a final piece and an end marker. Reassemble the pieces
before matching names or resolving the child. These records are private
to the network client and are never written to local V7 directories.
This adapter holds up to 65,504 bytes of records per directory. The
streamed ls command does not use this window.

| Sectors | Contents |
|---|---|
| 0-3 | Synthetic inode cache |
| 4-31 | Relative path records |
| 32-63 | Directory reader |
| 64-74 | Unused |
| 75-106 | Metadata mapper |
| 107-138 | Remote lookup code |
| 139 | Endpoint and cache state |
| 140-171 | File reader |
| 172-203 | Suspended foreground program |
| 208-335 | One 64 KiB data window |

#### Sequential reads and receive buffers

A cache miss saves the caller's X80 area and fetches up to 64 KiB on
either protocol. The window size and the wire request size differ.

| Interface | Maximum SMB READ | Maximum NFS READ |
|---|---:|---:|
| Uthernet II (W5100) | 8 KiB | 1 KiB |
| Uthernet (CS8900A) | 4 KiB | 1 KiB |
| LANceGS | 4 KiB | 1 KiB |

SMB reuses the session and open file identifier across adjacent windows.
It closes the file at EOF. Seeking or interrupting a transfer may leave
the old session waiting for server cleanup. The client advertises the
remaining byte count as a read-ahead hint. The server may ignore it.
Only one SMB request is outstanding at a time.

The W5100 handles TCP in hardware. The SMB receiver consumes the known
unread bytes in the socket ring before sampling the receive count again.
Full pages use auto-increment and an unrolled loop. On the CS8900A and
LANceGS the CPU handles TCP. After checking the SMB header, the reader
passes subsequent payload fragments directly from the receive frame to
the sector writer before sending the ACK. This saves an intermediate
copy. The LANceGS allows extra polling time before retransmission.

NFS uses UDP and retains the file handle between windows. A failed
cached-handle read can trigger a fresh pathname lookup. On the W5100 the
client sends the next READ before staging the previous validated reply.
Unmounting leaves staged bytes and saved program pages on the working disk.

A listing can include names up to 255 bytes. SMB names must be printable
ASCII. The remote lookup buffer holds 247 bytes for the relative path.
The updated BRK readers accept up to 127 bytes for the complete pathname,
including the mount point. Open modes 4 and 7 use the 128-byte DATA area
for file and directory names. They preserve the register save area and
never create or truncate a file. Legacy programs using the original PATH
field retain its 47-byte limit. Local V7 components remain 14 bytes.
Choose a short destination name for a local copy.

Each mount has twelve directory slots and sixteen file slots.
A file slot identifies an open object independently of its length. The
client uses the high 16 bits of the byte offset to fetch the required
64 KiB region. NFS and SMB file opens accept up to
32 MiB (33,554,432 bytes) inclusive. Larger files are rejected at open
rather than presented as truncated copies. This limit does not affect
the capacity returned by df. Avoid concurrent changes during reads.

The shell joins network name fragments before matching Tab completion.
The entire command, including arguments and separators, must still fit
in 155 characters. Use ls -lah to show sizes in binary units. Plain
ls -l keeps byte counts. NFS mtime and SMB LastWriteTime are displayed
in UTC. A dash indicates missing or unrepresentable metadata.

The SMB reader accepts an interim STATUS_PENDING reply and checks the
asynchronous identifier on the final response. Ctrl-C cancels
cksum at a packet or processing boundary without printing a partial
checksum. A pending network transaction can delay the return to the shell.

    cp /nfs/note /tmp
    cp /smb/long-document-name.pdf /tmp/doc.pdf
    cat /nfs/note > /tmp/test
    wc -c /tmp/test

When the destination is a directory, cp appends the source basename.
Use an explicit short name for a V7 destination if the source basename
exceeds 14 bytes. Existing destinations are protected against replacement.
Copying requires enough local space. Use dd with /dev/null to measure
reads without storing the whole file. A failed cat open reports the name
on the console. Shell redirection can still create an empty output file.

SMB negotiates the dialect over TCP port 445. It uses anonymous
NTLMSSP without SPNEGO or passwords and accepts guest or null sessions.
Servers requiring signing or encryption are incompatible. NFS uses
MOUNT v3 on the specified UDP port and NFSv3 on UDP 2049, with source
port 900 and AUTH_SYS UID and GID 65534. The mount forms
`192.0.2.11:892/export` and `192.0.2.11:892:/export` both select
mountd port 892. The short form `192.0.2.11:/export` uses port 20048.
Use both protocols only for public files on a trusted network.

### Network commands

On any supported card, run `dhcp` to request a lease or `dhcp -r` to use the startup settings.
Use `ftp` or `ftpcli` for interactive transfers. Start with `ftp host` to
resolve a DNS name. The interactive `open` command accepts names and IPv4 addresses.
Both data and control connections use the selected card. Use `binary`
for disk images, `ls` to list remote files and `bye` to close the session.
`wget` accepts HTTP and FTP URLs, a port, `-O`, `--user` and `--password`.
Credentials travel in clear text. Use only a trusted network.
 For a single download to a new V7
file, `smb get` and `nfs get` bypass the mount cache and disk window.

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

On Uthernet and LANceGS the TCP packet handler shares the code window
with the FTP and rsync clients. Each network operation reloads code from
the system disk. No RAMWorks bank is required. Uthernet II uses the W5100
socket engine and enables indirect auto-increment only for compatible accesses.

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


### SMB read errors

When a session fails, the mounted reader reopens the file and restarts
the affected window. It reduces the request size in steps down to 512
bytes. A retry can repeat data already received in that window. Avoid
modifying the source file during a copy.

After the last failure,
`SMB 08 C0000022 00002000` reports the command (08 means READ), NT
status (access denied here) and the first incomplete sector's byte
offset, all in hexadecimal. FFFFFFFF in the status field indicates
that the parser did not receive a valid status. A zero status can
also indicate a local staging or response validation failure.
