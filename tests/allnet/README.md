# Isolated Ethernet tests

Run from the project root on Linux after rebuilding the disk with
`sh rebuild.sh`. Install Python, a C compiler and MAME with TAP support.
Use an absolute ROM directory and a disposable test environment.

    export ROMDIR=/absolute/path/to/roms IMAGE=rebuilt.po
    sh tests/allnet/run.sh uthernet ext80 '' console

Select uthernet, lancegs or wiz, then ext80 or rw3, then an empty
argument or twarp. Choose console for the client suite, services for
inbound connections, bulk for byte comparisons or privileges for the
unprivileged account. The script runs on a private copy and prints
the console trace. A missing reply fails the check.

A preloaded test adapter connects the emulated Ethernet controller to
a local Python peer over a socket pair. The wiz case uses a Lua register
model instead. These tests do not measure throughput or interoperability
with external servers. All credentials are synthetic.

## FTP and ICMP

Use the ftp suite for wildcard expansion, restart and active data sockets.
The peer returns two distinct names for NLST, validates three uploads,
checks the offset of REST and initiates both active data connections.
The guest prints the downloads and the resumed file for comparison.
The flood suite runs ten groups of five requests and three groups of fifty.
Run one emulator at a time for timing tests. The Linux peer uses a one-hour
lease for these two suites. The other suites keep their short renewal lease.

    sh tests/allnet/run.sh lancegs rw3 twarp ftp
    sh tests/allnet/run.sh lancegs rw3 '' flood

## FreeBSD TAP replay

Use the FreeBSD TAP setup documented in docs/NET.md on an isolated
host-only segment with no other guests. Use the patched MAME build that
opens /dev/tap65 and reports the open in verbose output. The host needs
Python and 192.168.65.1/24 on tap65, with 192.168.65.2 unused. Allow
ICMP and both directions of the test TCP connections. No external FTP
server is needed. The in-memory peer only accepts this guest on port
2121 and checks data endpoints against the guest address. It exits after
one session. The script runs with a private copy of the image.

    export ROMDIR=/absolute/path/to/roms IMAGE=rebuilt.po
    for card in uthernet lancegs; do
        for ram in ext80 rw3; do
            sh tests/allnet/tap65.sh "$card" "$ram" ''
            sh tests/allnet/tap65.sh "$card" "$ram" twarp
        done
    done

These commands require native card emulation. The wiz Lua model has
no TAP connection and is deliberately excluded.

Use the following command to match wall-clock speed when testing a
time-sensitive receive path. Keep the emulator in the foreground.

    PACE=-throttle sh tests/allnet/run.sh lancegs ext80 twarp ftp

The default is unthrottled. Host scheduling can affect the private
peer and the emulator independently. Keep the traces from both runs.

The private FTP peer retains its final 226 segment until acknowledged.
To exercise TCP recovery, set DROP_ONE_226=1 when launching the ftp
suite on uthernet or lancegs. This drops exactly the first 226 segment.
Confirm TEST DROP 226 and TCP RETRY 226 in the trace and check the final
FTP result. The ICMP peer responds once per request with no retries.

Set TRACE_LAN=1 for the lancegs flood suite to log the ICMP sequence
byte at the slot 5 data port and the emulator timestamp. This code only
observes accesses. It assumes an untagged frame and a standard IPv4 header.
