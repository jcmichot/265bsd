#!/bin/sh
# Linux lab only. No physical NIC or route to the outside.
# Run this helper with sudo from 265bsd. Run MAME separately as the user.
set -eu
cd "$(dirname "$0")/.."
: "${SUDO_USER:?Use sudo from an unprivileged user}"
test -c /dev/net/tun || { echo "Missing /dev/net/tun"; exit 1; }
python=${LAB_PYTHON:-/usr/bin/python3}
client="bsd65-client-$$"
server="bsd65-server-$$"
dir=$(mktemp -d)
pids=""
cleanup() {
    for p in $pids; do kill "$p" 2>/dev/null || true; done
    wait || true
    ip netns del "$client" 2>/dev/null || true
    ip netns del "$server" 2>/dev/null || true
    rm -rf "$dir"
}
trap cleanup EXIT
trap 'exit 1' INT TERM
mkdir "$dir/files"
mkfifo "$dir/request" "$dir/response"
chown -R "$SUDO_USER" "$dir"
export LAB_SERVER=192.0.2.1 LAB_CLIENT=192.0.2.2
endpoint() {
    ip netns add "$1"
    ip -n "$1" link set lo up
    ip netns exec "$1" ip tuntap add dev "$2" mode tap
    ip -n "$1" addr add "$3/24" dev "$2"
    ip -n "$1" link set "$2" up
}
endpoint "$client" tap65 "$LAB_CLIENT"
endpoint "$server" tap66 "$LAB_SERVER"
/usr/bin/python3 -I netlab/tap-wire.py "$client" "$server" &
pids="$!"
ip netns exec "$server" runuser -u "$SUDO_USER" -- "$python" netlab/servers.py "$dir/files" &
pids="$pids $!"
ip netns exec "$client" runuser -u "$SUDO_USER" -- "$python" netlab/bridge.py "$dir" &
pids="$pids $!"
echo "Capture: sudo ip netns exec $client tcpdump -ni tap65"
echo "MAME: BSD65_NETLAB=$dir UTHERNET=0 RTC=nsc MOCKINGBOARD=0 sh mame-run.sh"
wait "$!"
